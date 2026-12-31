// GPL-3.0-only. Original SPF-I code by Zhuym07 / CkarFly. See TERMS.md for GPL 7(b), 7(c).
#pragma once
#include "scene_data.h"
namespace Film {
template<size_t N> void spriteRows(const uint8_t (&rows)[N][3]){
 for(auto &p:rows)rect(2*p[0],2*p[1],2*p[2],2);
}
void portrait(int f){
 if(f<24){
  if(f>=4 && f!=9 && f!=10 && f!=16 && f!=17 && f!=23)spriteRows(Alarm);
  return;
 }
 int k=(f-24)%32;
 if(k==9||k==10||k==25)spriteRows(Blink);
 else if(k%8>=3&&k%8<=5)spriteRows(Bob);
 else spriteRows(Standing);
 for(int j=0;j<2;j++){
  int r=22+20*j,w=(k/3)%6==j?5:7;
  for(int sign:{-1,1}){
   rect(2*(80+sign*r-w/2),2*(63-w/2),2*w,2*w);
   rect(2*(80-w/2),2*(63+sign*r-w/2),2*w,2*w);
  }
 }
}
void alert(int f){
 for(int i=-17;i<=17;i++)for(int j=-17;j<=17;j++){
  int d=i*i+j*j;
  if((d>=235&&d<=278)||(abs(i)<=1&&((j>=-10&&j<=3)||(j>=7&&j<=9))))
   rect(157+5*i,117+5*j,5,5);
 }
 for(int i=0;i<5;i++)rect(14+i*5,23-i*3,3,3+i*3);
 rect(276,13,27,12);rect(278,15,23,8,0);rect(303,16,3,6);
 for(int i=0;i<3;i++)rect(279+7*i,16,5,6);
 int first=37*(2*f%75)/75;
 for(int r=first;r<33 && r<=first+7;r+=7){
  for(int i=Slice[r][0];i<Slice[r][1];i++){
   auto p=Arc[i];rect(160+p[0],p[1],p[2],1,2);
   if(p[3])rect(161-p[0]-p[2],p[1],p[3],1,2);
  }

 }
}
void storm(int f){
 for(auto &b:Buildings){
  int x=b[0],h=b[1],y=233-h;
  rect(x,y,12,240-y,3);
  if(x%3==0)rect(x+4,y-8,1,9);
  for(int j=0;j<h/4;j++)for(int i=0;i<3;i++)
   if(b[2]&(1<<(3*j+i)))rect(x+3*i+1,y+2+4*j,2,2,4);
 }
 rect(0,232,320,8);
 for(auto &p:Drops){
  int x=((int64_t(p[0])*30+11LL*f*4194304)/(30*4194304))%320;
  int y=((int64_t(p[1])*30-int64_t(f)*p[2]+265LL*10*30*4194304)/(30*4194304))%265;
  if((y>60&&y<158&&x>18&&x<302)||y>=240)continue;
  int mid=(p[3]+1)/2;
  rect(x,y,1,mid,p[4]);rect(x-1,y+mid,1,p[3]+1-mid,p[4]);
 }
 static constexpr int onset[]={375,379,383,387,390,394,398,402,406,420,424,427,431,435,439,443,447,451};
 int count=0;
 while(count<18 && f>=onset[count])count++;
 for(auto &p:Letter)if(p[3]<=count)rect(2*p[0],2*p[1],2*p[2],2);
 if(count<18 || (f*10%282)<147){
  auto p=Cursor[count+(count>=9)];rect(2*p[0],2*p[1],20,6);
 }
 if(f<371){int y=2400*(f-360)/102;rect(0,y,320,240-y,7);}
}
void draw(bool retro,int f){
 memset(pixels,0,sizeof pixels);
 if(retro)portrait(f);else if(f<360)alert(f);else storm(f);
}
}
