#pragma once
#include <ArduinoJson.h>

bool hfPage=false;
unsigned hfTab=0;
uint32_t hfNext=0;
constexpr const char* hfNames[]={"POTA","DX","PROP","WIFI"};
constexpr uint16_t hfColors[]={0x47F1,0xFBBB,0x5DFF,0x7FE0};
void hfFrame(){
  screen.fillScreen(BG);
  screen.fillRoundRect(8,5,224,44,8,CARD);
  screen.drawCircle(24,20,8,ACC); screen.drawCircle(24,20,4,ACC);
  screen.fillCircle(24,20,1,ACC);
  screen.setTextSize(2); text(42,12,hfTab==3?"REDES WI-FI":"CENTRO HF");
  screen.setTextSize(1); text(42,33,"< TOCA PARA VOLVER",INK);
  bool online=WiFi.status()==WL_CONNECTED;
  screen.fillCircle(183,36,3,online?0x47F1:0xF986);
  text(191,33,online?"WiFi":"OFF",INK);
  for(int i=0;i<4;i++){
    menuButton(8+i*56,54,53,24,hfNames[i],i==hfTab);
  }
  screen.drawFastHLine(8,299,224,CARD);
  text(10,307,"ELIGE UNA PESTANA ARRIBA",INK);
}
void hfClearBody(){screen.fillRect(8,82,224,216,BG);}
void hfMessage(const char* msg){
  screen.fillRect(8,83,224,13,BG); text(10,85,msg,ACC);
}
struct HFSpot {float khz,lat,lon; bool mapped; char call[15], detail[13];};
struct HFResult { unsigned tab, n; int code; HFSpot spots[12]; String xml; };
HFResult hfResult;
QueueHandle_t hfDone=nullptr;
bool hfBusy=false;
int hfGet(HTTPClient &http, WiFiClientSecure &client, const char* host, const char* url){
  IPAddress ip;
  if(!WiFi.hostByName(host,ip)){
    Serial.printf("HF %s: DNS sin respuesta\n",host);
    return -100;
  }
  client.setInsecure();
  client.setHandshakeTimeout(12);
  http.useHTTP10(true);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setConnectTimeout(5000);
  http.setTimeout(7000);
  int code=http.begin(client,url)?http.GET():-1;
  char tls[100]={};
  int tlsCode=code<0?client.lastError(tls,sizeof tls):0;
  Serial.printf("HF %s: HTTP %d, TLS %d %s, heap %u, bloque %u\n",host,code,tlsCode,tls,ESP.getFreeHeap(),ESP.getMaxAllocHeap());
  return code;
}
const char* hfErrorText(int code){
  if(code==-100)return "DNS: no resuelve la fuente";
  if(code==-101)return "Descarga ocupada | reintento";
  if(code<0)return "Fallo de conexion HTTPS";
  return "Fuente sin respuesta util";
}
int solarCode=0;
String solarXml;
uint32_t solarNext=0;
bool solarAttempt=false,solarError=false;
String xmlField(const String &xml,const char *tag){
  String open=String("<")+tag+">",close=String("</")+tag+">";
  int a=xml.indexOf(open); if(a<0)return "";
  a+=open.length(); int b=xml.indexOf(close,a); if(b<0)return "";
  String v=xml.substring(a,b);v.trim();return v;
}
void propagation(){
  hfClearBody();
  hfMessage(solarXml.length() ? (solarError?"Datos guardados | sin actualizar":"CONDICIONES ESTIMADAS") :
    WiFi.status()!=WL_CONNECTED?"Sin Wi-Fi | abre WIFI":hfBusy?"Consultando propagacion...":hfErrorText(solarCode));
  String stamp=xmlField(solarXml,"updated");
  text(10,103,stamp.substring(0,36).c_str(),INK);
  text(102,123,"DIA",ACC);text(171,123,"NOCHE",ACC);
  const char *groups[]={"80m-40m","30m-20m","17m-15m","12m-10m"};
  for(int i=0;i<4;i++){
    int y=138+i*30;screen.fillRoundRect(8,y,224,26,6,CARD);
    text(15,y+9,groups[i]);
    for(int j=0;j<2;j++){
      String key=String("name=\"")+groups[i]+"\" time=\""+(j?"night":"day")+"\">";
      int a=solarXml.indexOf(key),b=a<0?-1:solarXml.indexOf("</band>",a);
      String v=b<0?String():solarXml.substring(a+key.length(),b);v.trim();
      int x=88+j*69;
      screen.fillCircle(x,y+13,4,v=="Good"?0x47F1:v=="Fair"?0xFDE0:v=="Poor"?0xF986:INK);
      text(x+9,y+9,v=="Good"?"BUENA":v=="Fair"?"REGULAR":v=="Poor"?"MALA":"S/D");
    }
  }
  text(10,265,"HAMQSL / N0NBH | NOAA SWPC",INK);
  text(10,278,"Estimacion general, no enlace local",INK);
}
void hfDownload(unsigned tab){
  HttpsSlot slot;
  if(!slot.acquired){hfResult.code=-101;return;}
  WiFiClientSecure client;
  HTTPClient http;
  if(tab==2){
    hfResult.code=hfGet(http,client,"www.hamqsl.com","https://www.hamqsl.com/solarxml.php");
    if(hfResult.code==200 && http.getSize()<=8192){
      String xml=http.getString();
      if(xml.length()<=8192 && xml.indexOf("<calculatedconditions>")>=0)hfResult.xml=std::move(xml);
    }
    return;
  }
  hfResult.code=tab==0?hfGet(http,client,"api.pota.app","https://api.pota.app/spot/activator"):
    hfGet(http,client,"new.dxsummit.fi","https://new.dxsummit.fi/api/v1/spots?include=HF");
  if(hfResult.code!=200)return;
  Stream &stream=http.getStream(); stream.setTimeout(3500);
  if(!stream.find("["))return;
  JsonDocument filter,doc;
  for(const char* key:{"frequency","latitude","longitude","activator","mode","reference","dx_call","dx_latitude","dx_longitude"}) filter[key]=true;
  auto &spots=hfResult.spots; unsigned &n=hfResult.n;
  uint32_t started=millis();
  for(unsigned row=0;row<160 && millis()-started<6500;++row){
    int c; do { c=stream.read(); if(c<0 && http.connected())delay(1); } while((c<0||isspace(c)||c==',')&&http.connected()&&millis()-started<6500);
    if(c==']'||c<0)break;
    if(c!='{')break;
    // Each provider returns flat JSON objects. Preserve quoted braces and escapes.
    char buf[1536];size_t len=1;buf[0]='{';bool quoted=false,escaped=false,done=false;int depth=1;
    while(millis()-started<6500 && len<sizeof(buf)-1){
      c=stream.read();if(c<0){if(!http.connected())break;delay(1);continue;}
      buf[len++]=char(c);
      if(!quoted && c=='{')++depth;
      if(!quoted && c=='}' && --depth==0){done=true;break;}
      if(escaped)escaped=false; else if(quoted&&c=='\\')escaped=true;else if(c=='"')quoted=!quoted;
    }
    if(!done)break;
    buf[len]=0;
    if(deserializeJson(doc,buf,DeserializationOption::Filter(filter)))continue;
    bool pota=tab==0;
    float f=doc["frequency"].is<const char*>()?atof(doc["frequency"]|""):doc["frequency"].as<float>();
    const char* call=doc[pota?"activator":"dx_call"]|"";
    if(!isfinite(f)||f<1800||f>30000||!*call)continue;
    auto &s=spots[n++];s.khz=f;
    s.lat=doc[pota?"latitude":"dx_latitude"]|999.f;s.lon=doc[pota?"longitude":"dx_longitude"]|999.f;
    s.mapped=fabs(s.lat)<=90&&fabs(s.lon)<=180&&(s.lat!=0||s.lon!=0);
    snprintf(s.call,sizeof s.call,"%s",call);
    if(pota)snprintf(s.detail,sizeof s.detail,"%.8s %.3s",doc["reference"]|"",doc["mode"]|"");
    if(n==(tab==1?8u:12u))break;
  }
}
void hfWorker(void*){
  hfDownload(hfResult.tab);
  uint8_t ready=1;
  xQueueSend(hfDone,&ready,portMAX_DELAY);
  vTaskDelete(nullptr);
}
HFResult hfCache[2];
void hfDrawSpots(const HFResult &data){
  unsigned n=data.n;
  const auto &spots=data.spots;
  if(!n && data.code!=200){hfMessage(hfErrorText(data.code));return;}
  if(!n){hfClearBody();hfMessage("Sin reportes HF utilizables");return;}
  hfClearBody();char line[48];
  unsigned mapped=0; drawMapRows(X,Y+35,W,H);
  for(unsigned i=0;i<n;i++)if(spots[i].mapped){
    int x=mx(spots[i].lon),y=my(spots[i].lat)+35;
    screen.fillCircle(x,y,4,ILI9341_BLACK);screen.fillCircle(x,y,2,hfColors[hfTab]);++mapped;
  }
  snprintf(line,sizeof line,"Puntos %u/%u%s",mapped,n,hfTab==1?" | aprox.":"");text(10,204,line,INK);
  hfMessage(hfTab==0?"Parques en el aire | POTA":"DX Summit | Reportes HF");
  for(unsigned i=0;i<min(n,4u);i++){
    const HFSpot &s=spots[i];int y=218+19*i;
    screen.fillRoundRect(8,y,224,17,4,CARD);
    text(12,y+5,s.call);snprintf(line,sizeof line,"%8.1f kHz",s.khz);text(79,y+5,line,hfColors[hfTab]);text(153,y+5,s.detail,INK);
  }
}

void hfPoll(){
  uint8_t ready;
  if(!hfBusy || xQueueReceive(hfDone,&ready,0)!=pdTRUE)return;
  hfBusy=false;
  unsigned tab=hfResult.tab;
  if(tab==2){
    solarAttempt=true;solarCode=hfResult.code;solarError=!hfResult.xml.length();
    if(!solarError)solarXml=std::move(hfResult.xml);
    solarNext=millis()+(solarError?60000UL:3600000UL);
  }else if(hfResult.n || !hfCache[tab].n)hfCache[tab]=hfResult;
  if(hfPage && hfTab==tab){
    hfNext=millis()+(hfResult.code==200?300000UL:60000UL);
    if(tab==2)propagation();else hfDrawSpots(hfCache[tab]);
  }
}
void hfRefresh(){
  if(hfTab<2 && hfCache[hfTab].n)hfDrawSpots(hfCache[hfTab]);
  if(WiFi.status()!=WL_CONNECTED){hfMessage("Sin Wi-Fi | abre WIFI");return;}
  if(hfTab==2 && solarAttempt && (int32_t)(millis()-solarNext)<0){propagation();hfNext=solarNext;return;}
  if(hfBusy){hfMessage(hfResult.tab==hfTab?"Consultando fuente...":"Esperando turno de descarga...");hfNext=millis()+1000;return;}
  if(!hfDone)hfDone=xQueueCreate(1,sizeof(uint8_t));
  hfResult=HFResult{};
  hfResult.tab=hfTab;
  hfBusy=hfDone && xTaskCreate(hfWorker,"hf",8192,nullptr,1,nullptr)==pdPASS;
  if(hfTab==2)propagation();
  hfMessage(hfBusy?"Actualizando en segundo plano...":"Sin recursos | reintento");
  if(!hfBusy)hfNext=millis()+5000;
}
