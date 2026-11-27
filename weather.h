#pragma once
#include <ArduinoJson.h>
#include <esp_heap_caps.h>

struct Weather {
  float temp, feels, humidity, pressure, wind, direction;
  int code;
  bool ok;
  bool zoneOk, dst, dstKnown, complete;
  int offset;
  char zone[48];
  int daylight;
};
struct WeatherSite { double lat, lon; };
QueueHandle_t wxResults;
bool wxPage=false, wxBusy=false;
WeatherSite wxSite;
uint32_t wxDue;

void wxWorker(void*) {
  const WeatherSite site=wxSite;
  Weather w{};
  int code=0;
  Serial.printf("Clima inicio: RAM libre=%u bloque=%u\n", ESP.getFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  {
  HttpsSlot slot;
  if(slot.acquired){
  WiFiClientSecure tls;
  tls.setInsecure();
  tls.setHandshakeTimeout(4);
  HTTPClient http;
  http.useHTTP10(true);
  http.setConnectTimeout(3500);
  http.setTimeout(5000);
  char url[300];
  snprintf(url,sizeof url,"https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&timezone=auto&current=temperature_2m,apparent_temperature,relative_humidity_2m,pressure_msl,wind_speed_10m,wind_direction_10m,weather_code,is_day",site.lat,site.lon);
  if(http.begin(tls,url)) {
    if((code=http.GET())==200) {
      JsonDocument doc;
      if(!deserializeJson(doc,http.getStream())) {
        JsonObject c=doc["current"];
        w.ok=c["temperature_2m"].is<float>() && c["apparent_temperature"].is<float>() && c["relative_humidity_2m"].is<float>() && c["pressure_msl"].is<float>() && c["wind_speed_10m"].is<float>() && c["wind_direction_10m"].is<float>() && c["weather_code"].is<int>();
        if(w.ok) w={c["temperature_2m"],c["apparent_temperature"],c["relative_humidity_2m"],c["pressure_msl"],c["wind_speed_10m"],c["wind_direction_10m"],c["weather_code"],true};
        w.daylight=c["is_day"] | -1;
        const char* name=doc["timezone"] | "";
        w.offset=doc["utc_offset_seconds"] | 99999;
        w.zoneOk=*name && w.offset>=-50400 && w.offset<=50400;
        snprintf(w.zone,sizeof w.zone,"%s",name);
      }
    }
    http.end();
  }
  }
  }
  Serial.printf("Clima Open-Meteo: HTTP=%d datos=%d RAM minima=%u\n",code,w.ok,ESP.getMinFreeHeap());
  // Publish the forecast before the optional daylight-saving lookup.
  if(w.zoneOk && WiFi.status()==WL_CONNECTED){
    xQueueSend(wxResults,&w,0);
    HttpsSlot slot;
    if(slot.acquired){
      WiFiClientSecure tls;
      tls.setInsecure();
      tls.setHandshakeTimeout(4);
      HTTPClient http;
      http.useHTTP10(true);
  http.setConnectTimeout(3500);
      http.setTimeout(5000);
      char url[150];
      snprintf(url,sizeof url,"https://timeapi.io/api/TimeZone/coordinate?latitude=%.4f&longitude=%.4f",site.lat,site.lon);
      if(http.begin(tls,url)){
        if(http.GET()==200){
          JsonDocument d;
          if(!deserializeJson(d,http.getStream()) && d["currentUtcOffset"]["seconds"].is<int>() && d["isDayLightSavingActive"].is<bool>()){
            const char* name=d["timeZone"] | "";
            const int offset=d["currentUtcOffset"]["seconds"];
            if(*name && offset>=-50400 && offset<=50400){
            w.offset=offset;
            w.dstKnown=true;
            w.dst=d["isDayLightSavingActive"];
            w.zoneOk=*name && w.offset>=-50400 && w.offset<=50400;
            snprintf(w.zone,sizeof w.zone,"%s",name);
            }
          }
        }
        http.end();
      }
    }
  }
  w.complete=true;
  xQueueSend(wxResults,&w,0);
  vTaskDelete(nullptr);
}
Weather wxZone{};
bool wx12, wxImperial;
const char* wxNotice=nullptr;
long wxMinute=-1;
// One reusable strip for the clock and all three weather cards.
GFXcanvas16 &wxStrip(){static GFXcanvas16 strip(224,64);return strip;}
void wxClock(bool force=false){
  time_t now=time(nullptr);
  const bool synced=now>1700000000;
  long minute=synced ? now/60 : 0;
  if(!force && wxMinute==minute)return;
  wxMinute=minute;
  auto &clock=wxStrip();
  if(!clock.getBuffer())return;
  clock.fillScreen(BG);
  clock.setTextSize(1);
  clock.fillRoundRect(0,0,224,58,8,CARD);
  auto label=[&](int x,int y,const char* value,uint16_t color=ILI9341_WHITE){
    clock.setCursor(x,y);clock.setTextColor(color);clock.print(value);
  };
  char b[32];
  if(synced){
    time_t local=now+(wxZone.zoneOk?wxZone.offset:0);
    struct tm t{};
    gmtime_r(&local,&t);
    if(wx12)snprintf(b,sizeof b,"%d:%02d %s",t.tm_hour%12?t.tm_hour%12:12,t.tm_min,t.tm_hour<12?"AM":"PM");
    else snprintf(b,sizeof b,"%02d:%02d",t.tm_hour,t.tm_min);
  }else snprintf(b,sizeof b,"--:--");
  clock.setTextSize(2);label(8,6,b);clock.setTextSize(1);
  clock.drawRoundRect(162,1,62,27,6,EDGE);
  label(177,10,wx12?"12 h":"24 h",ACC);
  if(wxZone.zoneOk){
    snprintf(b,sizeof b,"%.31s",wxZone.zone);label(8,30,b,ACC);
    label(8,43,!wxZone.dstKnown?"Hora de verano: sin confirmar":wxZone.dst?"Hora de verano: activa":"Hora de verano: inactiva",INK);
  }else label(8,36,synced?"UTC | Zona local no disponible":"Esperando sincronizacion",INK);
  screen.drawRGBBitmap(8,51,clock.getBuffer(),224,58);
}
// Compose only the animated tile, then transfer it without clearing the LCD.
void wxAnimate(const Weather &w, bool force=false){
  if(!w.ok)return;
  static uint32_t last=0, frame=0;
  uint32_t now=millis();
  if(!force && now-last<90)return;
  last=now;
  const unsigned f=++frame;
  static GFXcanvas16 tile(68,48);
  if(!tile.getBuffer())return;
  bool night=w.daylight==0;
  uint16_t sky=night?0x0844:0x19CE;
  tile.fillScreen(CARD);
  tile.fillRoundRect(0,0,68,48,6,sky);
  bool snow=(w.code>=71&&w.code<=77)||w.code==85||w.code==86;
  bool rain=!snow&&w.code>=51;
  if(night){
    for(int i=0;i<6;i++)tile.drawPixel(6+i*10,5+(i*13)%19,(f/5+i)%3?INK:ILI9341_WHITE);
    tile.fillCircle(46,16,8,0xFFF3);
    tile.fillCircle(50,12,7,sky);
  }else if(w.daylight==1){
    tile.fillCircle(46,16,7,ILI9341_YELLOW);
    for(int i=0;i<8;i++){
      float a=i*PI/4+0.06f*(f%104);
      tile.drawLine(46+9*cosf(a),16+9*sinf(a),46+12*cosf(a),16+12*sinf(a),ILI9341_YELLOW);
    }
  }
  if(w.code!=0){
    int x=22+abs((int)(f%24)-12)/4;
    uint16_t cloud=night?INK:0xDEFF;
    tile.fillRoundRect(x-10,19,34,10,5,cloud);
    tile.fillCircle(x,20,7,cloud);
    tile.fillCircle(x+10,18,9,cloud);
  }
  if(rain||snow)for(unsigned i=0;i<7;i++){
    int y=30+(f*(snow?1:3)+i*5)%14;
    int x=8+i*7+(snow?(y/3+i)%5:0);
    if(snow){tile.drawFastHLine(x-1,y,3,ILI9341_WHITE);tile.drawFastVLine(x,y-1,3,ILI9341_WHITE);}
    else tile.drawLine(x,y,x-2,y+3,ACC);
  }
  if(w.wind>=15)for(unsigned i=0;i<3;i++){
    int x=4+(f*(w.wind>=35?4:2)+i*17)%52;
    int y=32+i*5;
    tile.drawFastHLine(x,y,10,night?INK:ILI9341_WHITE);
    tile.drawPixel(x+10,y-1,ACC);
  }
  if(!night && w.daylight!=1 && w.code==0 && w.wind<15){
    tile.setCursor(31,18);tile.setTextColor(INK);tile.print('?');
  }
  screen.drawRGBBitmap(157,122,tile.getBuffer(),68,48);
}
void wxDraw(const Weather &w);
void wxFrame(){
  screen.fillScreen(BG);
  screen.fillRoundRect(8,6,224,40,8,CARD);
  text(17,22,"< VOLVER",ACC);
  screen.setTextSize(2); text(79,18,"CLIMA"); screen.setTextSize(1);
  wxNotice=nullptr;
  wxImperial=wifiPrefs.getBool("wxImperial",false);
  wx12=wifiPrefs.getBool("clock12",false);wxClock(true);
  menuButton(153,10,75,32,wxImperial?"F / IMP":"C / MET",true);
  text(13,305,"Open-Meteo | Estimacion local",INK);
  if(wxZone.ok)wxDraw(wxZone);
}
void wxDraw(const Weather &w){
  auto &body=wxStrip();
  if(!w.ok)return;
  if(!body.getBuffer()){
    screen.fillRect(8,113,224,182,BG);
    text(14,127,"RAM insuficiente para clima");
    Serial.println("Clima: no se pudo reservar RAM para pantalla");
    return;
  }
  body.fillScreen(BG);
  body.setTextSize(1);
  auto label=[&](int x,int y,const char* value,uint16_t color=ILI9341_WHITE){
    body.setCursor(x,y);body.setTextColor(color);body.print(value);
  };
  char b[48];
  const char unit=wxImperial?'F':'C';
  auto temp=[](float c){return wxImperial?c*1.8f+32:c;};
  body.fillRoundRect(0,2,224,62,8,CARD);
  body.setTextSize(3);
  snprintf(b,sizeof b,"%.1f %c",temp(w.temp),unit);label(10,9,b);
  body.setTextSize(1);
  snprintf(b,sizeof b,"Sensacion %.1f %c",temp(w.feels),unit);label(11,43,b,ACC);
  screen.drawRGBBitmap(8,113,body.getBuffer(),224,64);
  body.fillScreen(BG);
  body.fillRoundRect(0,0,224,50,8,CARD);
  snprintf(b,sizeof b,"Humedad %.0f%%",w.humidity);label(11,8,b);
  body.drawRoundRect(11,21,200,7,3,INK);
  body.fillRect(13,23,(int)(196*constrain(w.humidity,0.f,100.f)/100),3,ACC);
  if(wxImperial)snprintf(b,sizeof b,"Presion %.2f inHg",w.pressure*0.029529983f);
  else snprintf(b,sizeof b,"Presion %.0f hPa",w.pressure);
  label(11,35,b);
  screen.drawRGBBitmap(8,183,body.getBuffer(),224,56);
  body.fillScreen(BG);
  body.fillRoundRect(0,0,224,56,8,CARD);
  snprintf(b,sizeof b,"Viento %.1f %s",w.wind*(wxImperial?0.621371f:1.f),wxImperial?"mph":"km/h");label(11,12,b);
  snprintf(b,sizeof b,"Desde %.0f grados",w.direction);label(11,30,b,ACC);
  body.drawCircle(188,31,17,INK);label(185,3,"N");
  float a=w.direction*DEG_TO_RAD;
  int x=188+13*sin(a), y=31-13*cos(a);
  body.drawLine(188,31,x,y,ACC);body.fillCircle(x,y,3,ACC);
  screen.drawRGBBitmap(8,239,body.getBuffer(),224,56);
  wxAnimate(w,true);
}
void wxStatus(const char* message){
  if(wxZone.ok || wxNotice==message)return;
  wxNotice=message;
  screen.fillRect(8,113,224,32,BG);
  text(14,127,message);
}
void wxUnits(){
  wxImperial=!wxImperial;
  wifiPrefs.putBool("wxImperial",wxImperial);
  menuButton(153,10,75,32,wxImperial?"F / IMP":"C / MET",true);
  if(wxZone.ok)wxDraw(wxZone);
}
void wxTick(){
  if(wxPage){wxClock();wxAnimate(wxZone);if(wxBusy)wxStatus("Consultando clima local...");}
  static bool shownPartial=false;
  Weather w;
  if(wxBusy&&xQueueReceive(wxResults,&w,0)==pdTRUE){if(w.complete){wxBusy=false;wxDue=millis()+(w.ok&&w.zoneOk?600000UL:60000UL); }if(w.zoneOk){wxZone.zoneOk=true;wxZone.offset=w.offset;wxZone.dst=w.dst;wxZone.dstKnown=w.dstKnown;memcpy(wxZone.zone,w.zone,sizeof w.zone);}
    if(w.ok){wxZone.temp=w.temp;wxZone.feels=w.feels;wxZone.humidity=w.humidity;wxZone.pressure=w.pressure;wxZone.wind=w.wind;wxZone.direction=w.direction;wxZone.code=w.code;wxZone.daylight=w.daylight;wxZone.ok=true;}
    if(wxPage){if(w.zoneOk)wxClock(true);if(w.ok){if(!w.complete || !shownPartial)wxDraw(wxZone);}else wxStatus("Sin datos. Reintento automatico");}
    shownPartial=!w.complete&&w.ok;
  }
  if(!wxPage||wxBusy||(int32_t)(millis()-wxDue)<0)return;
  wxDue=millis()+2500;
  if(!gpsFix&&!OBSERVER_SET){wxStatus("Esperando posicion GPS...");return;}
  if(WiFi.status()!=WL_CONNECTED){wxStatus("Conecta Wi-Fi en HF > WIFI");return;}
  wxSite={obsLat,obsLon};
  if(!wxResults)wxResults=xQueueCreate(2,sizeof(Weather));
  wxBusy=wxResults&&xTaskCreate(wxWorker,"weather",8192,nullptr,1,nullptr)==pdPASS;
  wxStatus(wxBusy?"Consultando clima local...":"No se pudo iniciar la consulta");
}
