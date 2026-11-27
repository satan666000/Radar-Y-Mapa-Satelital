#pragma once
#include <Preferences.h>
Preferences wifiPrefs;
struct WifiProfile { char ssid[33]; char password[65]; } saved{}, pending{};
struct TouchCal {int16_t x0,y0,x1,y1; bool swap;} cal{};
TS_Point corners[4];
int calStep=0, netCount=-2, netOffset=0, netMode=0, keyPage=0;
bool netOpen=false, joining=false, calibrated=false;
uint32_t joinStart=0, retryWifiAt=0;
bool wifiOnline=false, wifiChanged=false;
String netName, netPass, netNote;
const char* keys[]={"abcdefghijklmnopqrstuvwxyz", "ABCDEFGHIJKLMNOPQRSTUVWXYZ", "0123456789!@#$%^&*()-_=+[]{}", "\\|;:'\",.<>/?`~ "};
void connectSaved(){
  retryWifiAt=millis()+30000UL;
  if(saved.ssid[0]) WiFi.begin(saved.ssid,saved.password);
  else if(WIFI_NAME[0]) WiFi.begin(WIFI_NAME,WIFI_PASSWORD);
}
void networkSetup(){
  WiFi.persistent(false);WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);
  wifiPrefs.begin("satwifi",false);
  if(wifiPrefs.isKey("profile"))wifiPrefs.getBytes("profile",&saved,sizeof saved);
  calibrated=wifiPrefs.isKey("touch-v3") && wifiPrefs.getBytes("touch-v3",&cal,sizeof cal)==sizeof cal && abs(cal.x1-cal.x0)>500 && abs(cal.y1-cal.y0)>500;
  saved.ssid[32]=saved.password[64]=0;
  connectSaved();configTime(0,0,"pool.ntp.org","time.nist.gov");
}
void netButton(int x,int y,int w,int h,const char* label){
  menuButton(x,y,w,h,label);
}
void networkFrame(){
  screen.fillRect(0,80,240,240,BG);
  text(10,85,netNote.substring(0,37).c_str(),ACC);
  if(joining)return;
  if(netMode==0){
    for(int i=0;i<6&&netOffset+i<netCount;i++){
      int j=netOffset+i;
      String label=WiFi.SSID(j).substring(0,24)+" "+String(WiFi.RSSI(j))+"dBm";
      if(WiFi.encryptionType(j)==WIFI_AUTH_OPEN)label+=" O";
      netButton(8,104+i*27,224,24,label.c_str());
    }
    netButton(8,270,64,25,"Buscar");netButton(77,270,45,25,"<");netButton(127,270,45,25,">");netButton(177,270,55,25,"Salir");
    netButton(8,297,224,22,"Recalibrar pantalla");
  }else{
    text(10,102,netName.substring(0,36).c_str(),INK);
    String label="Clave: ";for(unsigned i=0;i<min((unsigned)netPass.length(),27u);i++)label+='*';
    label+=" "+String(netPass.length());text(10,115,label.c_str(),INK);
    for(int i=0;keys[keyPage][i];i++){
      char key[]={keys[keyPage][i],0};netButton(8+i%7*32,132+i/7*30,29,27,key[0]==' '?"ESP":key);
    }
    netButton(8,254,65,24,"ABC/123");netButton(78,254,70,24,"Borrar");netButton(153,254,79,24,"Espacio");
    netButton(8,282,85,26,"Atras");netButton(99,282,133,26,"Conectar");
  }
}
void scanWifi(){
  if(netCount==WIFI_SCAN_RUNNING)return;
  WiFi.scanDelete();netOffset=0;netCount=WiFi.scanNetworks(true,false);
  netNote=netCount==WIFI_SCAN_RUNNING?"Buscando redes 2.4 GHz...":"No se pudo buscar. Reintenta.";
}
void startNetwork(){netOpen=true;netMode=0;calStep=0;netNote="Elige una red  |  O = abierta";if(calibrated)scanWifi();networkFrame();}
void endNetwork(){netOpen=false;netPass="";if(netCount!=WIFI_SCAN_RUNNING){WiFi.scanDelete();netCount=-2;}}
constexpr int CAL_L=12,CAL_R=227,CAL_T=12,CAL_B=307;
void saveCalibrationPoint(TS_Point p){
  corners[calStep++]=p;
  if(calStep!=4)return;
  calStep=0;
  cal.swap=abs(corners[1].y-corners[0].y)>abs(corners[1].x-corners[0].x);
  auto rawX=[](TS_Point p){return cal.swap?p.y:p.x;};
  auto rawY=[](TS_Point p){return cal.swap?p.x:p.y;};
  int dx1=rawX(corners[1])-rawX(corners[0]),dx2=rawX(corners[3])-rawX(corners[2]);
  int dy1=rawY(corners[2])-rawY(corners[0]),dy2=rawY(corners[3])-rawY(corners[1]);
  calibrated=abs(dx1)>500 && abs(dy1)>500 && abs(dx1-dx2)<abs(dx1)/3 && abs(dy1-dy2)<abs(dy1)/3;
  if(!calibrated)return;
  cal.x0=(rawX(corners[0])+rawX(corners[2]))/2;
  cal.x1=(rawX(corners[1])+rawX(corners[3]))/2;
  cal.y0=(rawY(corners[0])+rawY(corners[1]))/2;
  cal.y1=(rawY(corners[2])+rawY(corners[3]))/2;
  wifiPrefs.putBytes("touch-v3",&cal,sizeof cal);
}
int touchX(TS_Point p){return constrain(map(cal.swap?p.y:p.x,cal.x0,cal.x1,CAL_L,CAL_R),0L,239L);}
int touchY(TS_Point p){return constrain(map(cal.swap?p.x:p.y,cal.y0,cal.y1,CAL_T,CAL_B),0L,319L);}
void networkTap(TS_Point p){
  int x=touchX(p),y=touchY(p);
  if(joining)return;
  if(netMode==0){
    if(y>=270&&y<295){
      if(hit(x,y,8,270,64,25))scanWifi();
      else if(hit(x,y,77,270,45,25))netOffset=max(0,netOffset-6);
      else if(hit(x,y,127,270,45,25)){if(netOffset+6<netCount)netOffset+=6;}
      else if(hit(x,y,177,270,55,25)){endNetwork();return;}
    }else if(x>=8&&x<232&&y>=104&&y<266){
      int j=netOffset+(y-104)/27;
      if(j<netCount&&(y-104)%27<24){netName=WiFi.SSID(j);netPass="";keyPage=0;netMode=1;netNote="Escribe la clave de la red";}
    }
  }else if(y>=132&&y<252&&x>=8&&x<232){
    unsigned i=((y-132)/30)*7+(x-8)/32;
    if((x-8)%32>=29||(y-132)%30>=27||i>=strlen(keys[keyPage])||netPass.length()>=64)return;
    netPass+=keys[keyPage][i];
  }else if(hit(x,y,8,254,65,24)){
    keyPage=(keyPage+1)%4;
  }else if(hit(x,y,78,254,70,24)){
    if(netPass.length())netPass.remove(netPass.length()-1);
  }else if(hit(x,y,153,254,79,24)){
    if(netPass.length()<64)netPass+=' ';
  }else if(hit(x,y,8,282,85,26)||hit(x,y,99,282,133,26)){
    if(hit(x,y,8,282,85,26)){netMode=0;netPass="";netNote="Elige una red";}
    else if(netPass.length()&&netPass.length()<8)netNote="La clave necesita 8 caracteres";
    else{
      netName.toCharArray(pending.ssid,sizeof pending.ssid);netPass.toCharArray(pending.password,sizeof pending.password);
      netNote="Conectando...";WiFi.setAutoReconnect(false);WiFi.disconnect();WiFi.begin(pending.ssid,pending.password);joining=true;joinStart=millis();
    }
  }
  networkFrame();
}
void networkTick(){
  if(netCount==WIFI_SCAN_RUNNING){int n=WiFi.scanComplete();if(n!=WIFI_SCAN_RUNNING){netCount=n;netNote=n>0?"Elige una red  |  O = abierta":"Sin redes. Pulsa Buscar.";if(netOpen&&!netMode)networkFrame();else if(!netOpen){WiFi.scanDelete();netCount=-2;}}}
  bool online=WiFi.status()==WL_CONNECTED;
  wifiChanged=online!=wifiOnline;
  if(wifiChanged){
    wifiOnline=online;
    Serial.println(online?"WiFi: IP asignada":"WiFi: conexion perdida");
    if(online)configTime(0,0,"pool.ntp.org","time.nist.gov");
    else retryWifiAt=millis()+5000UL;
  }
  if(!joining){
    if(!online && netCount!=WIFI_SCAN_RUNNING && (saved.ssid[0]||WIFI_NAME[0]) && (int32_t)(millis()-retryWifiAt)>=0){
      Serial.printf("WiFi: reintento (estado %d)\n",int(WiFi.status()));
      connectSaved();
    }
    return;
  }
  if(WiFi.status()==WL_CONNECTED&&WiFi.SSID()==pending.ssid){
    if(wifiPrefs.putBytes("profile",&pending,sizeof pending)==sizeof pending){saved=pending;netNote="Red conectada y guardada";}
    else netNote="Conectada, pero no se guardo";
    netPass="";netMode=0;
  }else if(millis()-joinStart>=22000){WiFi.disconnect();connectSaved();netNote="Fallo: revisa clave y red 2.4GHz";}else return;
  if(!wifiOnline)Serial.printf("WiFi: intento manual fallido (estado %d)\n",int(WiFi.status()));
  pending={};joining=false;WiFi.setAutoReconnect(true);if(netOpen)networkFrame();
}
