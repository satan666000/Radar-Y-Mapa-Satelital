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
#include <sys/time.h>
#include <sgp4coord.h>
#include <TinyGPS++.h>
#include "config.h"
#include "worldmap.h"

#ifndef SATFINDER_VERSION
#define SATFINDER_VERSION "1.1.1"
#endif
Adafruit_ILI9341 screen(17,16,5);
XPT2046_Touchscreen touch(21);
Sgp4 orbit;
// Use ASCII for the display font.
uint8_t language=0;
const char* tr(const char* es,const char* en,const char* pt,const char* fr){
  switch(language){case 1:return en;case 2:return pt;case 3:return fr;default:return es;}
}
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
uint32_t lastPlot=0;
constexpr uint32_t RADAR_UPDATE_MS=125;
int markerX=-1,markerY=-1;
const char* satLabel(const char* raw){
  if(strcmp(raw,"Sube 145.990 / Baja 437.800 MHz")==0)return tr("Sube 145.990 / Baja 437.800 MHz","Up 145.990 / Down 437.800 MHz","Subida 145.990 / Descida 437.800 MHz","Montee 145.990 / Descente 437.800 MHz");
  if(strcmp(raw,"FM / Tono 67 Hz")==0)return tr("FM / Tono 67 Hz","FM / Tone 67 Hz","FM / Tom 67 Hz","FM / Tonalite 67 Hz");
  if(strcmp(raw,"Sube 145.850 / Baja 436.795 MHz")==0)return tr("Sube 145.850 / Baja 436.795 MHz","Up 145.850 / Down 436.795 MHz","Subida 145.850 / Descida 436.795 MHz","Montee 145.850 / Descente 436.795 MHz");
  if(strcmp(raw,"FM 67 Hz / Inicio 74.4 Hz")==0)return tr("FM 67 Hz / Inicio 74.4 Hz","FM 67 Hz / Start 74.4 Hz","FM 67 Hz / Inicio 74.4 Hz","FM 67 Hz / Demarrage 74.4 Hz");
  if(strcmp(raw,"Sin frecuencias verificadas")==0)return tr("Sin frecuencias verificadas","No verified frequencies","Sem frequencias verificadas","Pas de frequences verifiees");
  if(strcmp(raw,"Satelite de radioaficionados")==0)return tr("Satelite de radioaficionados","Amateur radio satellite","Satelite radioamador","Satellite radioamateur");
  if(strcmp(raw,"Sube 145.850 MHz")==0)return tr("Sube 145.850 MHz","Up 145.850 MHz","Subida 145.850 MHz","Montee 145.850 MHz");
  if(strcmp(raw,"Baja 435.400 MHz")==0)return tr("Baja 435.400 MHz","Down 435.400 MHz","Descida 435.400 MHz","Descente 435.400 MHz");
  if(strcmp(raw,"Sube 437.500 MHz")==0)return tr("Sube 437.500 MHz","Up 437.500 MHz","Subida 437.500 MHz","Montee 437.500 MHz");
  if(strcmp(raw,"FM / Tono 141.3 Hz / Horario")==0)return tr("FM / Tono 141.3 Hz / Horario","FM / Tone 141.3 Hz / Schedule","FM / Tom 141.3 Hz / Horario","FM / Tonalite 141.3 Hz / Horaire");
  if(strcmp(raw,"Baja 145.900 MHz")==0)return tr("Baja 145.900 MHz","Down 145.900 MHz","Descida 145.900 MHz","Descente 145.900 MHz");
  if(strcmp(raw,"Sube 435.100-435.120 MHz LSB")==0)return tr("Sube 435.100-435.120 MHz LSB","Up 435.100-435.120 MHz LSB","Subida 435.100-435.120 MHz LSB","Montee 435.100-435.120 MHz LSB");
  if(strcmp(raw,"Lineal inversor")==0)return tr("Lineal inversor","Inverting linear","Linear inversor","Lineaire inverseur");
  if(strcmp(raw,"Baja 145.855-145.875 MHz USB")==0)return tr("Baja 145.855-145.875 MHz USB","Down 145.855-145.875 MHz USB","Descida 145.855-145.875 MHz USB","Descente 145.855-145.875 MHz USB");
  if(strcmp(raw,"Sube 145.900-146.000 MHz LSB")==0)return tr("Sube 145.900-146.000 MHz LSB","Up 145.900-146.000 MHz LSB","Subida 145.900-146.000 MHz LSB","Montee 145.900-146.000 MHz LSB");
  if(strcmp(raw,"Lineal inversor / Horario")==0)return tr("Lineal inversor / Horario","Inverting linear / Schedule","Linear inversor / Horario","Lineaire inverseur / Horaire");
  if(strcmp(raw,"Baja 435.800-435.900 MHz USB")==0)return tr("Baja 435.800-435.900 MHz USB","Down 435.800-435.900 MHz USB","Descida 435.800-435.900 MHz USB","Descente 435.800-435.900 MHz USB");
  if(strcmp(raw,"Sube 435.130-435.150 MHz LSB")==0)return tr("Sube 435.130-435.150 MHz LSB","Up 435.130-435.150 MHz LSB","Subida 435.130-435.150 MHz LSB","Montee 435.130-435.150 MHz LSB");
  if(strcmp(raw,"Lineal inversor / En eclipse")==0)return tr("Lineal inversor / En eclipse","Inverting linear / In eclipse","Linear inversor / Em eclipse","Lineaire inverseur / En eclipse");
  if(strcmp(raw,"Baja 145.950-145.970 MHz USB")==0)return tr("Baja 145.950-145.970 MHz USB","Down 145.950-145.970 MHz USB","Descida 145.950-145.970 MHz USB","Descente 145.950-145.970 MHz USB");
  if(strcmp(raw,"Sube 145.935-145.965 MHz LSB")==0)return tr("Sube 145.935-145.965 MHz LSB","Up 145.935-145.965 MHz LSB","Subida 145.935-145.965 MHz LSB","Montee 145.935-145.965 MHz LSB");
  if(strcmp(raw,"Baja 435.610-435.640 MHz USB")==0)return tr("Baja 435.610-435.640 MHz USB","Down 435.610-435.640 MHz USB","Descida 435.610-435.640 MHz USB","Descente 435.610-435.640 MHz USB");
  if(strcmp(raw,"Plan de banda: AMSAT-DL")==0)return tr("Plan de banda: AMSAT-DL","Band plan: AMSAT-DL","Plano de banda: AMSAT-DL","Plan de bande : AMSAT-DL");
  if(strcmp(raw,"Transpondedor geoestacionario")==0)return tr("Transpondedor geoestacionario","Geostationary transponder","Transponder geoestacionario","Transpondeur geostationnaire");
  if(strcmp(raw,"Sin repetidor en este catalogo")==0)return tr("Sin repetidor en este catalogo","No repeater in this catalog","Sem repetidor no catalogo","Pas de relais au catalogue");
  if(strcmp(raw,"Estacion espacial")==0)return tr("Estacion espacial","Space station","Estacao espacial","Station spatiale");
  if(strcmp(raw,"Telescopio espacial")==0)return tr("Telescopio espacial","Space telescope","Telescopio espacial","Telescope spatial");
  if(strcmp(raw,"Orbita sujeta a disponibilidad")==0)return tr("Orbita sujeta a disponibilidad","Orbit subject to availability","Orbita sujeita a disponibilidade","Orbite selon disponibilite");
  if(strcmp(raw,"Sin frecuencias en el catalogo")==0)return tr("Sin frecuencias en el catalogo","No frequencies in catalog","Sem frequencias no catalogo","Pas de frequences au catalogue");
  if(strcmp(raw,"Sat. personalizado")==0)return tr("Sat. personalizado","Custom satellite","Sat. personalizado","Satellite personnalise");
  return raw;
}
const Satellite &sat(){return sats[selected];}
void text(int x,int y,const char *s,uint16_t color=ILI9341_WHITE){
  screen.setCursor(x,y); screen.setTextColor(color); screen.print(s);
}
String statusText;
void status(const char *s,bool alert=false){
  if(statusText==s)return;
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
  radarBuffer.setCursor(x-R-10,y-3); radarBuffer.print(tr("O","W","O","O"));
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
bool infoPage=false;
bool panelDirty=true;
void panel(){
  panelDirty=true; statusText=""; screen.fillRect(0,306,240,14,BG);
  screen.fillRect(0,0,240,306,BG);
  const char* labels[]={tr("ORBITA","ORBIT","ORBITA","ORBITE"),tr("CLIMA","WEATHER","TEMPO","METEO"),"RADIO","WI-FI",tr("INFO","ABOUT","INFO","INFOS")};
  for(int i=0;i<5;++i)menuButton(2+i*48,3,44,25,labels[i],i==0);
  const char* displayName=satLabel(sat().name);
  const int scale=strlen(displayName)<=13?2:1;
  screen.setTextSize(scale); text((240-strlen(displayName)*6*scale)/2,scale==2?34:39,displayName);
  screen.setTextSize(1); menuButton(3,30,33,23,"<"); menuButton(204,30,33,23,">");
  screen.fillRoundRect(8,54,224,118,8,CARD);
  drawMapRows(X,Y,W,H); observer();
  screen.fillRoundRect(8,176,224,96,8,CARD); radar();
  text(140,257,tr("RADAR HORIZONTE","HORIZON RADAR","RADAR","RADAR HORIZON"),ACC);
  text(130,197,tr("Esperando orbita","Waiting for orbit","Aguarda orbita","Orbite attendue"),INK);
  screen.fillRoundRect(8,276,224,28,6,CARD);
  if(sat().down[0]){
    text(13,278,satLabel(sat().radio),ACC);
    text(13,287,satLabel(sat().down),ILI9341_WHITE);
    text(13,296,satLabel(sat().tone),INK);
  }else{
    text(13,280,satLabel(sat().radio),ACC);
    text(13,292,satLabel(sat().tone),INK);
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
  if(!isfinite(lat)||!isfinite(lon)||!isfinite(alt)||fabs(lat)>90||fabs(lon)>360||alt<0){status(tr("Posicion orbital no valida","Invalid orbit position","Posicao orbital invalida","Position orbitale invalide"));return;}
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
  const bool bearing=local&&isfinite(az)&&isfinite(el);
  const double r=bearing?R*constrain((90-el)/90,0.0,1.0):0;
  const int px=bearing?CX-RADAR_X+lround(r*sin(az*DEG)):-1;
  const int py=bearing?CY-RY-lround(r*cos(az*DEG)):-1;
  static int lastX=-2,lastY=-2;
  static bool lastVisible=false;
  if(panelDirty||px!=lastX||py!=lastY||(el>=0)!=lastVisible){
    radar(px,py,el>=0);lastX=px;lastY=py;lastVisible=el>=0;
  }
  static String previous;
  snprintf(line,sizeof line,"%u/%d/%.2f/%.2f/%.0f/%.0f/%.0f/%.0f",selected,local,lat,lon,alt,local?az:0,local?el:0,local?orbit.satDist:0);
  if(previous==line && !panelDirty)return;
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
      row(61,el<0?tr("Bajo horizonte","Below horizon","Sob horizonte","Sous horizon"):tr("Sobre horizonte","Above horizon","Acima horizonte","Sur horizon"));
    }else row(44,local?tr("Sin azimut","No azimuth","Sem azimute","Sans azimut"):tr("Radar: falta GPS","Radar: no GPS","Radar: sem GPS","Radar : sans GPS"));
    screen.startWrite();
    screen.setAddrWindow(128,184,101,68);
    for(int y=0;y<68;++y)screen.writePixels(info.getBuffer()+y*RW+10,101);
    screen.endWrite();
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
constexpr const char* languageNames[]={"ESPANOL","ENGLISH","PORTUGUES","FRANCAIS"};
void infoFrame(){
  screen.fillScreen(BG);screen.setTextSize(1);
  menuButton(8,6,72,34,tr("< VOLVER","< BACK","< VOLTAR","< RETOUR"));
  screen.setTextSize(2);text(99,16,tr("INFO","ABOUT","INFO","INFOS"),ACC);screen.setTextSize(1);
  screen.fillRoundRect(8,48,224,166,8,CARD);
  screen.setTextSize(2);text(17,58,"SatFinder",ACC);screen.setTextSize(1);
  char ver[40];snprintf(ver,sizeof ver,"%s %s",tr("Version","Version","Versao","Version"),SATFINDER_VERSION);
  text(17,81,ver,INK);
  if(updateAvailable){snprintf(ver,sizeof ver,"%s %s",tr("Nueva:","New:","Nova:","Nouvelle :"),latestVersion);text(120,81,ver,0x07E0);}
  text(17,96,tr("Creador","Creator","Criador","Createur"),INK);
  screen.setTextSize(2);text(17,109,"KALIMAN/KO6EAI");screen.setTextSize(1);
  text(17,134,"Marauder v6.1 / ESP32",ACC);
  text(17,151,tr("Mapa orbital y radar en vivo","Orbit map and live radar","Mapa orbital e radar ao vivo","Carte orbitale et radar en direct"),INK);
  text(17,165,tr("Avisos de pase: 10 grados","Pass alerts: 10 degrees","Avisos de passagem: 10 graus","Alertes de passage : 10 degres"),INK);
  text(17,179,tr("HF: POTA, DX y propagacion","HF: POTA, DX and propagation","HF: POTA, DX e propagacao","HF : POTA, DX et propagation"),INK);
  text(17,193,tr("GPS, clima local y Wi-Fi","GPS, local weather and Wi-Fi","GPS, tempo local e Wi-Fi","GPS, meteo locale et Wi-Fi"),INK);
  text(12,222,tr("IDIOMA","LANGUAGE","IDIOMA","LANGUE"),ACC);
  for(int i=0;i<4;++i)menuButton(8+(i%2)*116,236+(i/2)*38,108,34,languageNames[i],i==language);
}

bool catalog=false;
unsigned catalogPage=0;
void calibrationFrame(){
  screen.fillScreen(BG);text(39,125,tr("CALIBRACION TACTIL","TOUCH CALIBRATION","CALIBRACAO DE TOQUE","CALIBRAGE TACTILE"),ACC);
  text(25,150,tr("Toca el centro y suelta","Tap center and release","Toque o centro e solte","Touchez le centre et relachez"));
  screen.setCursor(77,174);screen.printf(tr("Punto %d de 4","Point %d of 4","Ponto %d de 4","Point %d sur 4"),calStep+1);
  int x=(calStep&1)?CAL_R:CAL_L,y=(calStep&2)?CAL_B:CAL_T;
  screen.drawCircle(x,y,10,ACC);screen.drawFastHLine(x-7,y,15,ACC);screen.drawFastVLine(x,y-7,15,ACC);
}
void catalogFrame(){
  screen.fillScreen(BG);menuButton(8,5,224,32,tr("< VOLVER  /  CATALOGO ORBITAL","< BACK / ORBITAL CATALOG","< VOLTAR / CATALOGO ORBITAL","< RETOUR / CATALOGUE ORBITAL"));
  for(unsigned i=0;i<7 && catalogPage*7+i<count;++i){
    unsigned j=catalogPage*7+i;int y=44+i*32;
    menuButton(8,y,224,29,"",j==selected);satelliteIcon(23,y+14);
    text(39,y+10,satLabel(sats[j].name),j==selected?BG:ILI9341_WHITE);
  }
  netButton(8,275,104,35,tr("< Anterior","< Previous","< Anterior","< Precedent"));netButton(128,275,104,35,tr("Siguiente >","Next >","Proximo >","Suivant >"));
}
// Banner de arranque: se dibuja con la retroiluminacion apagada y se muestra al encenderla.
void splashBanner(){
  screen.fillScreen(BG);
  screen.fillRect(0,0,240,6,ACC);
  screen.fillRoundRect(8,90,224,100,10,CARD);
  screen.drawRoundRect(8,90,224,100,10,ACC);
  satelliteIcon(120,112);
  screen.setTextSize(3);text(36,132,"SatFinder",ILI9341_WHITE);
  screen.setTextSize(1);
  text(34,166,tr("Radar y Mapa Satelital","Satellite Radar & Map","Radar e Mapa de Satelites","Radar et carte satellite"),ACC);
  text(60,230,"KALIMAN/KO6EAI",INK);
  text(54,244,"ESP32 / Marauder v6.1",EDGE);
  screen.fillRect(0,314,240,6,ACC);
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
  networkSetup();
  language=wifiPrefs.getUChar("ui-lang",wifiPrefs.getBool("menu-en",false)?1:0);
  if(language>=4)language=0;
  splashBanner(); digitalWrite(32,HIGH); delay(1500);
  panel();
  requests=xQueueCreate(1,sizeof(Request));results=xQueueCreate(1,sizeof(Result));
  if(!requests||!results||xTaskCreate(orbitWorker,"orbit",8192,nullptr,1,nullptr)!=pdPASS)requests=nullptr;
  if(!calibrated)calibrationFrame();else status(tr("Conectando al Wi-Fi...","Connecting to Wi-Fi...","Conectando ao Wi-Fi...","Connexion Wi-Fi..."));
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
// Autodeteccion de nuevas versiones: consulta el ultimo release de GitHub cada 6 h.
char latestVersion[16]="";
bool updateAvailable=false;
uint32_t updateNext=0;
void parseVersion(const char *s,int v[3]){
  if(*s=='v'||*s=='V')++s;
  v[0]=v[1]=v[2]=0;
  sscanf(s,"%d.%d.%d",&v[0],&v[1],&v[2]);
}
void updateCheck(){
  if(!wifiOnline||(int32_t)(millis()-updateNext)<0)return;
  updateNext=millis()+21600000UL;
  HttpsSlot slot; if(!slot.acquired){updateNext=millis()+60000UL;return;}
  WiFiClientSecure tls; tls.setInsecure(); tls.setHandshakeTimeout(4);
  HTTPClient http; http.setConnectTimeout(3000);http.setTimeout(4500);
  http.setUserAgent("SatFinder");
  if(!http.begin(tls,"https://api.github.com/repos/satan666000/Radar-Y-Mapa-Satelital/releases/latest")){updateNext=millis()+600000UL;return;}
  const int code=http.GET();
  if(code==200){
    WiFiClient &stream=http.getStream();
    if(stream.find("\"tag_name\":\"")){
      String tag=stream.readStringUntil('"');
      int a[3],b[3];parseVersion(tag.c_str(),a);parseVersion(SATFINDER_VERSION,b);
      tag.toCharArray(latestVersion,sizeof latestVersion);
      updateAvailable=memcmp(a,b,sizeof a)!=0&&(a[0]>b[0]||(a[0]==b[0]&&(a[1]>b[1]||(a[1]==b[1]&&a[2]>b[2]))));
      if(updateAvailable)Serial.printf("Nueva version disponible: %s (actual %s)\n",latestVersion,SATFINDER_VERSION);
    }
  }else if(code!=404)updateNext=millis()+600000UL;
  http.end();
}
void loop(){
  readGps();networkTick();updateCheck();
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
    if(infoPage){
      if(hit(x,y,8,6,72,34)){infoPage=false;panel();oldGps=-1;lastPlot=0;}
      else for(uint8_t i=0;i<4;++i){
        if(hit(x,y,8+(i%2)*116,236+(i/2)*38,108,34)&&i!=language){
          language=i;wifiPrefs.putUChar("ui-lang",language);infoFrame();break;
        }
      }
    }else if(wxPage){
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
      for(int i=0;i<5;++i){
        if(!hit(x,y,2+i*48,3,44,25))continue;
        if(i==0){catalog=true;catalogPage=selected/7;catalogFrame();}
        else if(i==1){wxPage=true;wxDue=millis();wxFrame();}
        else if(i==4){infoPage=true;infoFrame();}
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
  const uint32_t tick=millis();
  const uint32_t interval=(catalog||wxPage||hfPage||infoPage)?1000:RADAR_UPDATE_MS;
  const bool newPosition=haveOrbit && now>=1700000000 && (!lastPlot || tick-lastPlot>=interval);
  if(newPosition){
    lastPlot=tick;
    timeval current{};
    gettimeofday(&current,nullptr);
    orbit.findsat(getJulianFromUnix(current.tv_sec + current.tv_usec * 1e-6));
    if((gpsFix||OBSERVER_SET)&&isfinite(orbit.satEl)){
      if(orbit.satEl<=PASS_RESET)passLatched=false;
      else if(orbit.satEl>=PASS_ENTER&&!passLatched){
        passLatched=passNotice=true;passStarted=millis();
        Serial.printf("Pase local: %s, elevacion %.1f grados\n",sat().name,orbit.satEl);
      }
    }
  }
  if(passNotice&&millis()-passStarted>=PASS_NOTICE_MS)passNotice=false;
  if(catalog||wxPage||infoPage){delay(25);return;}
  if(hfPage){
    if(hfTab!=3&&!down&&(int32_t)(millis()-hfNext)>=0){hfNext=millis()+(wifiOnline?300000UL:5000UL);hfRefresh();}
    delay(25);return;
  }
  int state=gpsFix?3:OBSERVER_SET?2:gpsDetected?1:0;
  if(oldGps!=state){
    oldGps=state;
    screen.fillRect(12,55,216,9,CARD);
    text(20,55,state==3?tr("GPS: ubicacion actual","GPS: current location","GPS: posicao atual","GPS : position actuelle"):state==2?tr("GPS sin posicion / usando config","No GPS fix / using config","Sem GPS / usando config","Sans GPS / position configuree"):state==1?tr("GPS: buscando posicion","GPS: finding location","GPS: buscando posicao","GPS : recherche de position"):tr("GPS: sin datos","GPS: no data","GPS: sem dados","GPS : sans donnees"),ILI9341_CYAN);
  }
  if(gpsDirty&&!haveOrbit){drawMapRows(X,Y,W,H);observer();gpsDirty=false;}
  {
    if(passNotice){
      char notice[40];snprintf(notice,sizeof notice,"%s: %.22s",tr("PASE LOCAL","LOCAL PASS","PASSAGEM","PASSAGE LOCAL"),satLabel(sat().name));
      status(notice,true);
    }else if(updateAvailable&&WiFi.status()==WL_CONNECTED){
      char upd[40];snprintf(upd,sizeof upd,"%s %s",tr("Nueva version:","New version:","Nova versao:","Nouvelle version :"),latestVersion);
      status(upd);
    }else if(WiFi.status()!=WL_CONNECTED)status(haveOrbit?tr("Sin Wi-Fi / Prediccion local","No Wi-Fi / local prediction","Sem Wi-Fi / previsao local","Sans Wi-Fi / calcul local"):tr("Sin Wi-Fi | toca WIFI","No Wi-Fi / tap WIFI","Sem Wi-Fi / toque WIFI","Sans Wi-Fi / touche WIFI"));
    else if(now<1700000000){status(tr("Sincronizando reloj por Internet...","Syncing clock online...","Sincronizando relogio...","Synchronisation de l'heure..."));}
    else {
      status(loading&&!haveOrbit?tr("Descargando orbita...","Downloading orbit...","Baixando orbita...","Chargement de l'orbite..."):haveOrbit?((gpsFix||OBSERVER_SET)?tr("CelesTrak / Posicion calculada","CelesTrak / Position calculated","CelesTrak / Posicao calculada","CelesTrak / Position calculee"):tr("Radar: esperando ubicacion GPS","Radar: waiting for GPS fix","Radar: aguardando GPS","Radar : en attente du GPS")):requests?tr("Sin orbita reciente / Reintento","No recent orbit / retrying","Sem orbita recente / repetindo","Orbite indisponible / nouvel essai"):tr("Error de memoria orbital","Orbit memory error","Erro de memoria orbital","Erreur memoire orbitale"));
    }
    if(newPosition)plot();
  }
  delay(25);
}
