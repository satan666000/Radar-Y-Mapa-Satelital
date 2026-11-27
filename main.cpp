#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_ILI9341.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <TJpg_Decoder.h>
#include <XPT2046_Touchscreen.h>
#include <Sgp4.h>
#include <time.h>
#include <TinyGPS++.h>
#include "config.h"
#include "worldmap.h"

Adafruit_ILI9341 screen(17,16,5);
XPT2046_Touchscreen touch(21);
Sgp4 orbit;
struct Satellite { unsigned id; const char *name; const char *radio; const char *tone; const char *down = ""; };
constexpr Satellite sats[] = {
  {25544,"ISS","Sube 145.990 / Baja 437.800 MHz","FM / Tono 67 Hz"},
  {27607,"SO-50","Sube 145.850 / Baja 436.795 MHz","FM 67 Hz / Inicio 74.4 Hz"},
  {43017,"AO-91","Sin frecuencias verificadas","Satelite de radioaficionados"},
  // IDs: SatNOGS. Nominal frequencies: AMSAT FM/linear lists and Orbital Radar.
  {61781,"AO-123","Sube 145.850 MHz","FM / Tono 67 Hz","Baja 435.400 MHz"},
  {43678,"PO-101","Sube 437.500 MHz","FM / Tono 141.3 Hz / Horario","Baja 145.900 MHz"},
  {43803,"JO-97","Sube 435.100-435.120 MHz LSB","Lineal inversor","Baja 145.855-145.875 MHz USB"},
  {24278,"FO-29","Sube 145.900-146.000 MHz LSB","Lineal inversor / Horario","Baja 435.800-435.900 MHz USB"},
  {39444,"AO-73","Sube 435.130-435.150 MHz LSB","Lineal inversor / En eclipse","Baja 145.950-145.970 MHz USB"},
  {44909,"RS-44","Sube 145.935-145.965 MHz LSB","Lineal inversor","Baja 435.610-435.640 MHz USB"},
  {43700,"QO-100","Plan de banda: AMSAT-DL","Transpondedor geoestacionario"},
  {48274,"TIANGONG","Sin repetidor en este catalogo","Estacion espacial"},
  {20580,"HUBBLE","Sin repetidor en este catalogo","Telescopio espacial"},
  {44713,"STARLINK-1007","Sin repetidor en este catalogo","Orbita sujeta a disponibilidad"},
  {EXTRA_NORAD,"Sat. personalizado","Sin frecuencias en el catalogo",""}
};
constexpr unsigned count = sizeof(sats)/sizeof(*sats)-(EXTRA_NORAD==0);
constexpr uint16_t BG=0x0842,CARD=0x19A9,INK=0xB6BB,ACC=0x5FBA,EDGE=0x436E;
constexpr int X=20,Y=64,W=200,H=100,CX=68,CY=224,R=37;
TinyGPSPlus gps;
HardwareSerial gpsPort(2);
constexpr uint32_t gpsBauds[]={9600,38400,115200};
unsigned gpsSpeed=0;
uint32_t gpsProbe=0;
bool gpsDetected=false, gpsFix=false, gpsDirty=false;
double obsLat=OBS_LAT,obsLon=OBS_LON;
constexpr double DEG=PI/180.0;
uint8_t pixels[W*H];
void drawMapRows(int x,int y,int width,int height,int srcX=0,int srcY=0){
  uint16_t row[W];
  screen.startWrite();
  screen.setAddrWindow(x,y,width,height);
  for(int j=0;j<height;++j){
    for(int i=0;i<width;++i){
      uint8_t c=pixels[(srcY+j)*W+srcX+i];
      unsigned r=c>>5,g=(c>>2)&7,b=c&3;
      row[i]=((r*31/7)<<11)|((g*63/7)<<5)|(b*31/3);
    }
    screen.writePixels(row,width);
  }
  screen.endWrite();
}
unsigned selected=0;
bool haveOrbit=false;
// One notification per pass; hysteresis avoids repeats near the horizon.
constexpr double PASS_ENTER=10.0, PASS_RESET=5.0;
bool passLatched=false;
uint32_t passStarted=0;
bool passNotice=false;
constexpr uint32_t PASS_NOTICE_MS=60000;
uint32_t nextFetch=0;
time_t lastPlot=0;
int markerX=-1,markerY=-1;
const Satellite &sat(){return sats[selected];}
void text(int x,int y,const char *s,uint16_t color=ILI9341_WHITE){
  screen.setCursor(x,y); screen.setTextColor(color); screen.print(s);
}
String statusText;
void status(const char *s){
  if(statusText==s)return;
  const bool alert=strncmp(s,"PASE LOCAL:",11)==0;
  statusText=s; screen.fillRect(0,306,240,14,alert?0x07E0:BG);
  text(10,309,s,alert?ILI9341_BLACK:INK);
}
bool jpegBlock(int16_t x,int16_t y,uint16_t w,uint16_t h,uint16_t *data){
  if(x<0||y<0||x>=W||y>=H)return true;
  for(unsigned row=0;row<h && y+row<H;++row)
    for(unsigned col=0;col<min<unsigned>(w,W-x);++col){
      uint16_t c=data[row*w+col];
      pixels[(y+row)*W+x+col]=((c>>8)&0xE0)|((c>>6)&0x1C)|((c>>3)&3);
    }
  return true;
}
int mx(double lon){return X+constrain(lround((lon+180)*(W-1)/360),0L,W-1L);}
int my(double lat){return Y+constrain(lround((90-lat)*(H-1)/180),0L,H-1L);}
void satelliteIcon(int x,int y,Adafruit_GFX &screen=::screen,uint16_t accent=0xFD20){
  screen.fillRoundRect(x-9,y-5,19,11,3,ILI9341_BLACK);
  screen.fillRect(x-8,y-2,5,5,0x4DFF);
  screen.fillRect(x+4,y-2,5,5,0x4DFF);
  screen.drawFastHLine(x-8,y,17,ILI9341_WHITE);
  screen.fillRoundRect(x-3,y-4,7,9,2,ILI9341_WHITE);
  screen.fillRect(x-1,y-2,3,4,accent);
}
void observer(){if(gpsFix||OBSERVER_SET)screen.fillCircle(mx(obsLon),my(obsLat),2,ILI9341_CYAN);}
// Compose the entire radar off-screen: no visible erase between frames.
constexpr uint16_t RADAR_MARKER=0x07E0; // RGB565 neon lime
constexpr int RADAR_X=12, RY=177, RW=114, RH=95;
GFXcanvas16 &radarCanvas(){static GFXcanvas16 canvas(RW,RH);return canvas;}
void radar(int px=-1,int py=-1,bool visible=false){
  auto &radarBuffer=radarCanvas();
  if(!radarBuffer.getBuffer())return;
  constexpr int x=CX-RADAR_X,y=CY-RY;
  radarBuffer.fillScreen(0x1083);
  radarBuffer.fillCircle(x,y,R+2,0x2147);
  for(int angle=0;angle<360;angle+=45){
    radarBuffer.drawLine(x,y,x+lround(R*sin(angle*DEG)),y-lround(R*cos(angle*DEG)),0x426B);
  }
  radarBuffer.drawCircle(x,y,R/3,0x426B);
  radarBuffer.drawCircle(x,y,2*R/3,0x426B);
  radarBuffer.drawCircle(x,y,R,0xCE59);
  radarBuffer.setTextColor(ILI9341_WHITE);
  radarBuffer.setCursor(x-2,1); radarBuffer.print("N");
  radarBuffer.setCursor(x-2,RH-8); radarBuffer.print("S");
  radarBuffer.setCursor(x+R+4,y-3); radarBuffer.print("E");
  radarBuffer.setCursor(x-R-10,y-3); radarBuffer.print("O");
  if(px>=0){
    if(visible){
      radarBuffer.drawLine(x,y,px,py,RADAR_MARKER);
      satelliteIcon(px,py,radarBuffer,RADAR_MARKER);
    }else radarBuffer.drawCircle(px,py,4,RADAR_MARKER);
  }
  screen.startWrite();
  screen.setAddrWindow(RADAR_X,RY,RW,RH);
  screen.writePixels(radarBuffer.getBuffer(),RW*RH);
  screen.endWrite();
}
bool hit(int x,int y,int l,int t,int w,int h){return x>=l&&x<l+w&&y>=t&&y<t+h;}
void menuButton(int x,int y,int w,int h,const char *label,bool active=false){
  screen.fillRoundRect(x,y,w,h,6,active?ACC:CARD);
  screen.drawRoundRect(x,y,w,h,6,active?ACC:EDGE);
  text(x+(w-int(strlen(label))*6)/2,y+(h-8)/2,label,active?BG:ILI9341_WHITE);
}
constexpr const char *menuLabels[]={"ORBITA","CLIMA","RADIO","WI-FI"};
bool panelDirty=true;
void panel(){
  panelDirty=true; statusText=""; screen.fillRect(0,306,240,14,BG);
  screen.fillRect(0,0,240,306,BG);
  for(int i=0;i<4;++i)menuButton(3+i*60,3,54,25,menuLabels[i],i==0);
  const int scale=strlen(sat().name)<=13?2:1;
  screen.setTextSize(scale); text((240-strlen(sat().name)*6*scale)/2,scale==2?34:39,sat().name);
  screen.setTextSize(1); menuButton(3,30,33,23,"<"); menuButton(204,30,33,23,">");
  screen.fillRoundRect(8,54,224,118,8,CARD);
  drawMapRows(X,Y,W,H); observer();
  screen.fillRoundRect(8,176,224,96,8,CARD); radar();
  text(140,257,"RADAR / HORIZONTE",ACC);
  text(130,197,"Esperando orbita",INK);
  screen.fillRoundRect(8,276,224,28,6,CARD);
  if(sat().down[0]){
    text(13,278,sat().radio,ACC);
    text(13,287,sat().down,ILI9341_WHITE);
    text(13,296,sat().tone,INK);
  }else{
    text(13,280,sat().radio,ACC);
    text(13,292,sat().tone,INK);
  }
  markerX=markerY=-1;
  lastPlot=0;
}
void restoreMapRegion(int cx, int cy) {
  const int left = max(X, cx - 9);
  const int right = min(X + W - 1, cx + 9);
  const int top = max(Y, cy - 5);
  const int bottom = min(Y + H - 1, cy + 5);
  const int width = right - left + 1;
  if(width>0 && bottom>=top)drawMapRows(left,top,width,bottom-top+1,left-X,top-Y);
  observer();
}

void plot(){
  double lat=orbit.satLat,lon=orbit.satLon,alt=orbit.satAlt;
  if(!isfinite(lat)||!isfinite(lon)||!isfinite(alt)||fabs(lat)>90||fabs(lon)>360||alt<0){status("Posicion orbital no valida");return;}
  lon=fmod(lon+540,360)-180;
  int x=constrain(mx(lon),X+9,X+W-10),y=constrain(my(lat),Y+5,Y+H-6);
  if(gpsDirty){drawMapRows(X,Y,W,H);observer();markerX=markerY=-1;gpsDirty=false;}
  if(x!=markerX||y!=markerY){
    if(markerX>=0)restoreMapRegion(markerX,markerY);
    satelliteIcon(x,y); markerX=x;markerY=y;
  }
  char line[64];
  const bool local=gpsFix||OBSERVER_SET;
  const double az=orbit.satAz,el=orbit.satEl;
  static String previous;
  snprintf(line,sizeof line,"%u/%d/%.2f/%.2f/%.0f/%.0f/%.0f/%.0f",selected,local,lat,lon,alt,local?az:0,local?el:0,local?orbit.satDist:0);
  if(previous==line && !panelDirty)return;
  const bool redraw=panelDirty;
  previous=line; panelDirty=false;
  GFXcanvas16 &info=radarCanvas();
  if(info.getBuffer()){
    info.fillScreen(CARD); info.setTextColor(ILI9341_WHITE);
    info.setTextWrap(false);
    auto row=[&](int y,const char *str){info.setCursor(12,y);info.print(str);};
    snprintf(line,sizeof line,"Lat %+.2f",lat);row(1,line);
    snprintf(line,sizeof line,"Lon %+.2f",lon);row(12,line);
    snprintf(line,sizeof line,"Alt %.0f km",alt);row(23,line);
    if(local&&isfinite(az)&&isfinite(el)){
      snprintf(line,sizeof line,"Az %.0f / El %+.0f",az,el);row(37,line);
      snprintf(line,sizeof line,"Dist %.0f km",orbit.satDist);row(49,line);
      row(61,el<0?"Bajo horizonte":"Sobre horizonte");
    }else row(44,local?"Sin azimut":"Radar: falta GPS");
    screen.startWrite();
    screen.setAddrWindow(128,184,101,68);
    for(int y=0;y<68;++y)screen.writePixels(info.getBuffer()+y*RW+10,101);
    screen.endWrite();
  }
  const bool bearing=local&&isfinite(az)&&isfinite(el);
  const double r=bearing?R*constrain((90-el)/90,0.0,1.0):0;
  const int px=bearing?CX-RADAR_X+lround(r*sin(az*DEG)):-1;
  const int py=bearing?CY-RY-lround(r*cos(az*DEG)):-1;
  static int lastX=-2,lastY=-2;
  static bool lastVisible=false;
  if(redraw||px!=lastX||py!=lastY||(el>=0)!=lastVisible){
    radar(px,py,el>=0);lastX=px;lastY=py;lastVisible=el>=0;
  }
}
bool tleLine(const String &s,char n,unsigned id){
  if(s.length()!=69||s[0]!=n||s[1]!=' '||!isDigit(s[68]))return false;
  unsigned sum=0; for(int i=0;i<68;++i)sum+=isDigit(s[i])?s[i]-'0':s[i]=='-';
  return sum%10==unsigned(s[68]-'0') && s.substring(2,7).toInt()==id;
}
constexpr double MAX_TLE_AGE_SEC = 14.0 * 86400.0;
bool isTleFresh(const String &line1, time_t now) {
  const int year = line1.substring(18, 20).toInt();
  tm epoch = {};
  epoch.tm_year = year + (year < 57 ? 100 : 0);
  epoch.tm_mday = 1;
  const double dayOfYear = line1.substring(20, 32).toDouble();
  if (dayOfYear < 1.0 || dayOfYear >= 367.0) return false;
  const double ageSec = fabs(difftime(now, mktime(&epoch)) - (dayOfYear - 1.0) * 86400.0);
  return ageSec <= MAX_TLE_AGE_SEC;
}

// The ESP32 shares a small heap between TLS clients. Serialize handshakes
// and response processing so an orbital download cannot starve an HF request.
SemaphoreHandle_t httpsMutex=nullptr;
struct HttpsSlot {
  bool acquired=httpsMutex && xSemaphoreTake(httpsMutex,pdMS_TO_TICKS(12000))==pdTRUE;
  ~HttpsSlot(){if(acquired)xSemaphoreGive(httpsMutex);}
};
struct Request { unsigned index, generation; };
struct Result { Request req; char a[70],b[70]; bool ok, limited; };
QueueHandle_t requests=nullptr, results=nullptr;
unsigned generation=0;
bool loading=false;
bool fetchOrbit(time_t now, Result &out){
  HttpsSlot slot; if(!slot.acquired)return false;
  unsigned id=sats[out.req.index].id;
  WiFiClientSecure tls; tls.setInsecure(); tls.setHandshakeTimeout(4);
  HTTPClient http; http.setConnectTimeout(3000);http.setTimeout(4500);
  String url="https://celestrak.org/NORAD/elements/gp.php?FORMAT=2LE&CATNR="+String(id);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if(!http.begin(tls,url))return false;
  int code=http.GET(); String body;
  if(code==200 && http.getSize()<=512)body=http.getString();
  out.limited=code==429||code==403;
  http.end(); body.trim();
  int split=body.indexOf('\n'); if(split<0)return false;
  String a=body.substring(0,split),b=body.substring(split+1); a.trim();b.trim();
  if(!tleLine(a,'1',id)||!tleLine(b,'2',id))return false;
  if(!isTleFresh(a,now))return false;
  a.toCharArray(out.a,sizeof out.a);b.toCharArray(out.b,sizeof out.b);return true;
}
void orbitWorker(void*){
  for(;;){Result r{};xQueueReceive(requests,&r.req,portMAX_DELAY);
    r.ok=WiFi.status()==WL_CONNECTED && fetchOrbit(time(nullptr),r);
    xQueueOverwrite(results,&r);
  }
}
#include "network.h"
bool catalog=false;
unsigned catalogPage=0;
void calibrationFrame(){
  screen.fillScreen(BG);text(39,125,"CALIBRACION TACTIL",ACC);
  text(25,150,"Toca el centro y suelta");
  screen.setCursor(77,174);screen.printf("Punto %d de 4",calStep+1);
  int x=(calStep&1)?CAL_R:CAL_L,y=(calStep&2)?CAL_B:CAL_T;
  screen.drawCircle(x,y,10,ACC);screen.drawFastHLine(x-7,y,15,ACC);screen.drawFastVLine(x,y-7,15,ACC);
}
void catalogFrame(){
  screen.fillScreen(BG);menuButton(8,5,224,32,"< VOLVER  /  CATALOGO ORBITAL");
  for(unsigned i=0;i<7 && catalogPage*7+i<count;++i){
    unsigned j=catalogPage*7+i;int y=44+i*32;
    menuButton(8,y,224,29,"",j==selected);satelliteIcon(23,y+14);
    text(39,y+10,sats[j].name,j==selected?BG:ILI9341_WHITE);
  }
  netButton(8,275,104,35,"< Anterior");netButton(128,275,104,35,"Siguiente >");
}
void setup(){
  Serial.begin(115200);
  httpsMutex=xSemaphoreCreateMutex();
  for(int pin:{17,21,14}){pinMode(pin,OUTPUT);digitalWrite(pin,HIGH);}
  pinMode(32,OUTPUT);digitalWrite(32,LOW);
  SPI.begin(18,19,23,17);
  screen.begin(26000000);screen.setRotation(0);
  gpsPort.setRxBufferSize(4096);
  gpsPort.begin(gpsBauds[0],SERIAL_8N1,4,-1);
  gpsProbe=millis();
  touch.begin();
  TJpgDec.setJpgScale(4);TJpgDec.setSwapBytes(false);TJpgDec.setCallback(jpegBlock);
  TJpgDec.drawJpg(0,0,worldmap,sizeof worldmap);
  orbit.site(OBS_LAT,OBS_LON,0);
  panel(); digitalWrite(32,HIGH);
  networkSetup();
  requests=xQueueCreate(1,sizeof(Request));results=xQueueCreate(1,sizeof(Result));
  if(!requests||!results||xTaskCreate(orbitWorker,"orbit",8192,nullptr,1,nullptr)!=pdPASS)requests=nullptr;
  if(!calibrated)calibrationFrame();else status("Conectando al Wi-Fi...");
}
void readGps(){
  while(gpsPort.available())gps.encode(gpsPort.read());
  if(gps.passedChecksum())gpsDetected=true;
  if(!gpsDetected && millis()-gpsProbe>=2500){
    gpsProbe=millis();gpsSpeed=(gpsSpeed+1)%3;gpsPort.updateBaudRate(gpsBauds[gpsSpeed]);
  }
  bool fix=gps.location.isValid()&&gps.location.age()<12000;
  double lat=fix?gps.location.lat():OBS_LAT,lon=fix?gps.location.lng():OBS_LON;
  if(fix!=gpsFix)lastPlot=0;
  if(fix!=gpsFix || mx(lon)!=mx(obsLon) || my(lat)!=my(obsLat))gpsDirty=true;
  gpsFix=fix;obsLat=lat;obsLon=lon;
  if(fix||OBSERVER_SET)orbit.site(lat,lon,fix&&gps.altitude.isValid()&&gps.altitude.age()<12000?gps.altitude.meters():0);
}
#include "hf.h"
#include "weather.h"
void loop(){
  readGps();networkTick();
  if(wifiChanged){
    if(wifiOnline){
      solarNext=hfNext=wxDue=millis();
      if(!haveOrbit&&!loading)nextFetch=millis();
    }
    if(hfPage && hfTab!=3)hfFrame();
  }
  wxTick();hfPoll();
  static int oldGps=-1;
  static bool wasDown=false;
  static TS_Point lastPoint;
  bool down=touch.touched();
  static uint32_t lastDown=0;
  if(down){lastPoint=touch.getPoint();lastDown=millis();wasDown=true;}
  const bool tap=!down&&wasDown&&millis()-lastDown>=45;
  if(tap)wasDown=false;
  if(!calibrated){
    if(tap){saveCalibrationPoint(lastPoint);if(calibrated){panel();oldGps=-1;}else calibrationFrame();}
    delay(25);return;
  }
  if(tap){
    int x=touchX(lastPoint),y=touchY(lastPoint);
    if(wxPage){
      if(hit(x,y,151,6,81,40)){wxUnits();}
      else if(hit(x,y,8,6,67,40)){wxPage=false;panel();oldGps=-1;lastPlot=0;}
      else if(hit(x,y,170,50,62,29)){wx12=!wx12;wifiPrefs.putBool("clock12",wx12);wxClock(true);}
    }else if(catalog){
      if(hit(x,y,8,5,224,32)){catalog=false;panel();oldGps=-1;lastPlot=0;}
      else if(y>=275){
        if(hit(x,y,8,275,104,35)&&catalogPage){--catalogPage;catalogFrame();}
        else if(hit(x,y,128,275,104,35)&&(catalogPage+1)*7<count){++catalogPage;catalogFrame();}
      }
      else if(x>=8&&x<232&&y>=44&&y<268&&(y-44)%32<29){unsigned j=catalogPage*7+(y-44)/32;
        if(j<count){if(j!=selected){selected=j;++generation;passLatched=passNotice=false;haveOrbit=false;loading=false;nextFetch=millis();}
          catalog=false;panel();oldGps=-1;lastPlot=0;}}
    }else if(hfPage){
      if(hit(x,y,8,5,224,44)){if(hfTab==3)endNetwork();hfPage=false;panel();oldGps=-1;lastPlot=0;}
      else if(y<79 && y>=54 && x>=8 && x<232){if(hfTab==3)endNetwork();hfTab=(x-8)/56;hfFrame();hfNext=millis();if(hfTab==3)startNetwork();}
      else if(hfTab==3 && netOpen && !joining && netMode==0 && hit(x,y,8,297,224,22)){
        endNetwork();hfPage=false;wifiPrefs.remove("touch-v3");calibrated=false;calStep=0;calibrationFrame();
      }else if(hfTab==3 && y>=80){networkTap(lastPoint);if(!netOpen){hfTab=0;hfFrame();hfNext=millis();}}
    }else if(hit(x,y,204,30,33,23)||hit(x,y,3,30,33,23)){
      selected=(selected+(x<40?count-1:1))%count;++generation;passLatched=passNotice=false;haveOrbit=false;loading=false;nextFetch=millis();
      panel();oldGps=-1;lastPlot=0;
    }else{
      for(int i=0;i<4;++i){
        if(!hit(x,y,3+i*60,3,54,25))continue;
        if(i==0){catalog=true;catalogPage=selected/7;catalogFrame();}
        else if(i==1){wxPage=true;wxDue=millis();wxFrame();}
        else{hfPage=true;hfTab=i==3?3:0;hfFrame();hfNext=millis();if(hfTab==3)startNetwork();}
        break;
      }
    }
  }
  Result result;
  if(results && xQueueReceive(results,&result,0)==pdTRUE && result.req.generation==generation){
    loading=false;
    nextFetch=millis()+(result.ok?21600000UL:result.limited?3600000UL:60000UL);
    if(result.ok){orbit.init(sat().name,result.a,result.b);haveOrbit=true;lastPlot=0;}
  }
  const time_t now=time(nullptr);
  if(wifiOnline && now>=1700000000 && !loading && requests &&
      (int32_t)(millis()-nextFetch)>=0){
    Request r{selected,generation};loading=xQueueOverwrite(requests,&r)==pdTRUE;
  }
  const bool newPosition=haveOrbit && now>=1700000000 && now!=lastPlot;
  if(newPosition){
    lastPlot=now;
    orbit.findsat((unsigned long)now);
    if((gpsFix||OBSERVER_SET)&&isfinite(orbit.satEl)){
      if(orbit.satEl<=PASS_RESET)passLatched=false;
      else if(orbit.satEl>=PASS_ENTER&&!passLatched){
        passLatched=passNotice=true;passStarted=millis();
        Serial.printf("Pase local: %s, elevacion %.1f grados\n",sat().name,orbit.satEl);
      }
    }
  }
  if(passNotice&&millis()-passStarted>=PASS_NOTICE_MS)passNotice=false;
  if(catalog||wxPage){delay(25);return;}
  if(hfPage){
    if(hfTab!=3&&!down&&(int32_t)(millis()-hfNext)>=0){hfNext=millis()+(wifiOnline?300000UL:5000UL);hfRefresh();}
    delay(25);return;
  }
  int state=gpsFix?3:OBSERVER_SET?2:gpsDetected?1:0;
  if(oldGps!=state){
    oldGps=state;
    screen.fillRect(12,55,216,9,CARD);
    text(20,55,state==3?"GPS: ubicacion actual":state==2?"GPS sin posicion / usando config":state==1?"GPS: buscando posicion":"GPS: sin datos",ILI9341_CYAN);
  }
  if(gpsDirty&&!haveOrbit){drawMapRows(X,Y,W,H);observer();gpsDirty=false;}
  {
    if(passNotice){
      char notice[40];snprintf(notice,sizeof notice,"PASE LOCAL: %s",sat().name);
      status(notice);
    }else if(WiFi.status()!=WL_CONNECTED)status(haveOrbit?"Sin Wi-Fi / Prediccion local":"Sin Wi-Fi | toca WIFI");
    else if(now<1700000000){status("Sincronizando reloj por Internet...");}
    else {
      status(loading&&!haveOrbit?"Descargando orbita...":haveOrbit?((gpsFix||OBSERVER_SET)?"CelesTrak / Posicion calculada":"Radar: esperando ubicacion GPS"):requests?"Sin orbita reciente / Reintento":"Error de memoria orbital");
    }
    if(newPosition)plot();
  }
  delay(25);
}
