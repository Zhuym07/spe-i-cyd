#pragma once
// Original SPF-I pixel clock. All geometry is in 320 x 240 screen coordinates.
#include <esp_timer.h>
#include <time.h>
namespace Desk {
static int zone=8*3600;
static bool manual=false;
static int hour=12,minute=0;
static int64_t offset=0;
int seconds(){
 if(manual)return int((esp_timer_get_time()/1000000+offset+zone+86400)%86400);
 time_t now=time(nullptr);
 return now<1700000000?-1:int((now%86400+zone+86400)%86400);
}
void adjust(){
 int t=seconds();
 if(t>=0){hour=t/3600;minute=t/60%60;}
 enter(CLOCK_SET);
}
void press(int x,int y){
 if(y>=177){
  if(x<160){
   int64_t uptime=esp_timer_get_time()/1000000;
   offset=hour*3600+minute*60-uptime-zone;
   manual=true;
  }
  enter(NET_MENU);
 }else if(y>=38){
  int &v=x<160?hour:minute;
  int mod=x<160?24:60;
  v=(v+mod+(y<121?1:-1))%mod;
 }
 nextDraw=0;
}
// Pixel numerals, 7 columns; the same masks drive the small seconds counter.
constexpr uint8_t digits[10][10]={
 {62,127,99,99,99,99,99,99,127,62},
 {12,28,60,12,12,12,12,12,63,63},
 {62,127,99,3,7,30,60,112,127,127},
 {126,127,3,3,30,31,3,99,127,62},
 {6,14,30,54,102,102,127,127,6,6},
 {127,127,96,96,126,127,3,99,127,62},
 {30,62,96,96,126,127,99,99,127,62},
 {127,127,3,6,6,12,12,24,24,24},
 {62,127,99,99,62,127,99,99,127,62},
 {62,127,99,99,127,63,3,3,62,60}
};
// Original 16x16 field icons: radio, pointer, archive, alarm, envelope, cup.
constexpr uint16_t icons[][16]={
 {8,16,32,64,32766,16386,24570,16386,23854,21802,23854,16386,32766,8200,0,0},
 {0,8192,12288,14336,15360,15872,16128,16256,16320,16352,15872,13056,8576,384,192,0},
 {0,0,15360,9216,16894,32770,16386,24575,8193,8193,8193,8193,16382,0,0,0},
 {0,960,4128,8208,16648,16648,16648,16840,16424,16392,8208,4128,4032,0,0,0},
 {0,0,0,32766,24582,20490,18450,17442,16962,16770,16386,16386,32766,0,0,0},
 {0,1152,2304,1152,0,32760,16398,16394,16394,16398,8208,4128,4032,0,32766,0}
};
void icon(int id,int x,int y,int scale,int ink){
 for(int r=0;r<16;r++)for(int i=0;i<16;i++)
  if(icons[id][r]&(0x8000>>i))rect(x+i*scale,y+r*scale,scale,scale,ink);
}
void digit(int x,int y,int n,int scale,int ink){
 for(int r=0;r<10;r++)for(int i=0;i<7;i++)
  if(digits[n][r]&(64>>i))rect(x+i*scale,y+r*scale,scale,scale,ink);
}
void draw(){
 int t=seconds();
 const bool editing=screen==CLOCK_SET;
 const bool waiting=t<0&&!editing;
 if(waiting)t=0;
 if(editing)t=hour*3600+minute*60;
 int h=t/3600,m=t/60%60,s=t%60;
 rect(0,0,320,240,3);
 for(int y=0;y<240;y+=4)for(int x=(y&4);x<320;x+=8)rect(x,y,2,2,4);
 for(int j=0;j<6;j++)for(int i=0;i<7;i++)
  icon((i+3*j)%6,i*54-12+(j%2)*24,(j==5?206:4+j*40),2,5);
 // Stepped drop shadow and pinstripe title bar.
 rect(20,45,288,164,1);rect(13,38,288,164,1);rect(16,41,282,158,2);
 for(int y=47;y<64;y+=4)rect(22,y,270,2,1);
 rect(21,45,22,22,2);icon(3,24,48,1,1);
 rect(95,44,124,23,2);
 Shelf::text(109,47,editing?"SET  /  TIME":"SPF-I  CLOCK",218,1);
 rect(16,70,282,3,1);
 for(int i=0;i<4;i++){
  int x=30+i*60+(i>=2?22:0);
  int n=i==0?h/10:i==1?h%10:i==2?m/10:m%10;
  if(waiting)rect(x+4,117,41,8,1);else digit(x,86,n,7,1);
 }
 if(editing||!(s&1)){rect(152,101,10,10,6);rect(152,131,10,10,6);}
 if(editing){
  for(int x:{84,230}){
   rect(x-9,77,18,4,6);rect(x-2,73,4,12,6);
   rect(x-9,165,18,4,6);
  }
  rect(16,177,282,22,1);
  rect(159,180,2,16,2);
  Shelf::text(70,180,uiText("确定","SAVE"),217,2);
  Shelf::text(212,180,uiText("返回","BACK"),297,2);
 }else if(waiting){
  rect(16,169,282,2,1);
  Shelf::text(126,177,uiText("未校时","NO TIME"),290,1);
 }else{
  rect(16,169,282,2,1);
  for(int i=0;i<60;i++)rect(27+i*4,181-(i%5?0:4),2,i%5?8:12,i<=s?6:7);
  digit(271,180,s/10,1,1);digit(281,180,s%10,1,1);
 }
}
}
