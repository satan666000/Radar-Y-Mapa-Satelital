#pragma once
// Dedicated companion rail: never drawn on a map, chart or animation canvas.
void paintBuddyRail(int y,uint16_t tint,const char* message,Mood mood,int hop=0){
  screen.fillRect(8,y,224,18,BG);
  clipBuddy(screen,8+hop,y+2,tint,mood);
  if(!message || !*message)return;
  screen.fillTriangle(33,y+9,39,y+5,39,y+13,tint);
  screen.fillRoundRect(37,y,195,18,5,CARD);
  screen.drawRoundRect(37,y,195,18,5,tint);
  char line[32];snprintf(line,sizeof line,"%.31s",message);
  text(42,y+5,line,tint);
}

static int buddyY=-1;
static uint16_t buddyTint;
static Mood buddyMood;
static char buddyMessage[32];
static bool quakeBubble;
static bool buddyDirty;
void buddyRail(int y,uint16_t tint,const char* message,Mood mood=Mood::Calm){
  buddyY=y;buddyTint=tint;buddyMood=mood;
  snprintf(buddyMessage,sizeof buddyMessage,"%.31s",message?message:"");
  buddyDirty=true;
  if(!quakeBubble)paintBuddyRail(y,tint,buddyMessage,mood);
}

void buddyRail(int y,uint16_t tint,const char* message,bool excited){
  buddyRail(y,tint,message,excited?Mood::Joy:Mood::Calm);
}
