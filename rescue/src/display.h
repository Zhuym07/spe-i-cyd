#pragma once
#include "../../shared/display.h"
// 5x7 columns. The recovery UI uses no assets from the application or card.
static const char letters[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-/: ";
static const uint8_t glyphs[][5]={
 {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},{24,20,18,127,16},
 {39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},
 {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},
 {127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},
 {127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},
 {127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
 {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},
 {97,81,73,69,67},{0,96,96,0,0},{8,8,8,8,8},{32,16,8,4,2},{0,54,54,0,0},{}
};
static uint8_t canvas[240][40];
static String password;
static const char *why="MAINTENANCE";
static void label(int x,int y,const char *s){
 for(;*s&&x<=310;s++,x+=12){
  auto p=strchr(letters,*s);if(!p)continue;
  for(int c=0;c<10;c++)for(int r=0;r<14;r++)
   if(glyphs[p-letters][c/2]&(1<<(r/2)))canvas[y+r][(x+c)/8]|=1<<((x+c)%8);
 }
}
static void show(const char *msg,int pct=-1){
 memset(canvas,0,sizeof canvas);
 label(12,9,"SPF-I       RECOVERY 19");
 label(12,44,why);label(12,67,msg);
 if(password.length()){
  label(12,107,"WI-FI   SPF-I-REC");
  label(12,133,"KEY");label(108,133,password.c_str());
  label(12,159,"HTTP://192.168.4.1");
 }
 label(12,211,pct<0?"BOOT / RETRY APP":"KEEP POWER CONNECTED");
 lcd.beginTransaction(SPISettings(20000000,MSBFIRST,SPI_MODE0));
 digitalWrite(CS,LOW);window(320,240);
 static uint16_t row[320];
 for(int j=0;j<240;j++){
  int y=reverseRows?239-j:j;
  for(int x=0;x<320;x++){
   bool ink=(canvas[y][x/8]>>(x%8))&1;
   if(y<32||y==94||(y>=189&&y<196&&x>=12&&x<12+296*pct/100))ink=!ink;
   row[x]=__builtin_bswap16(ink?0x10e3:0xaf4b);
  }
  lcd.writeBytes((uint8_t*)row,sizeof row);
 }
 digitalWrite(CS,HIGH);lcd.endTransaction();backlight(true);
}
