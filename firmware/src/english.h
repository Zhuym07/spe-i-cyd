#pragma once
// Overlay only the captions on the original 320 x 240 bitmaps.
namespace EnglishUI {
using Shelf::text;
void label(int x,int y,int w,const char* s){
 rect(x,y,w,22,0);text(x+2,y+3,s,x+w);
}
void switchLabel(){
 rect(206,9,105,26,1);rect(210,11,98,22,0);
 text(englishUI?243:231,14,englishUI?"中文":"English");
}
void calibration(int n){
 // The calibration bitmap already contains the complete Chinese instructions.
 if(!englishUI)return;
 const char* hints[]={"Tap each cross in turn","Tap the center again","Off target. Try again","Save failed. Retry"};
 rect(85,52,150,24);text(104,56,"Calibrate touch",235,0);
 rect(40,150,240,48,0);
 text(160-4*strlen(hints[n-7]),154,hints[n-7]);
 text(92,178,"Lift after each tap");
}
void page(int n){
 const char* titles[]={"Foundation","Animations","Arcane monitor","Field pass","Settings","Settings","Controls","","","","","Display","Animations"};
 rect(9,9,135,26);text(14,14,titles[n],144,0);
 label(12,213,209,"");
 if(n==0||n==4||n==5){
  const char* rows[]={"Animations","Inbox","Tools","Field pass","Settings","","Idle events","Calibrate touch","Controls","Display"};
  for(int i=0;i<5;i++)label(59,43+33*i,212,rows[(n?5:0)+i]);
  if(!n)text(16,216,"Select an item");
 }else if(n==1||n==12){
  const char* films[]={"Incoming call","The Storm","Vertin / Standby","Loop playback"};
  for(int i=0;i<4;i++)label(59,43+33*i,190,films[i]);
  text(217,145,n==12?"On":"Off");
  label(15,175,289,n==12?"Repeat selected animation":"Return to standby after playback");
  text(12,216,"Tap: photo   Hold: exit");
 }else if(n==2){
  label(14,46,107,"Light sensor");label(221,46,88,"Intensity");
  label(14,177,288,"Cover the sensor to see changes");
  text(16,216,"Tap to reset baseline");
 }else if(n==3){
  rect(122,46,188,120,0);text(136,62,"VERTIN");text(136,99,"Role   Timekeeper");text(136,135,"Access Field");
  text(16,216,"ST. PAVLOV");
 }else if(n==6){
  rect(10,40,300,162,0);
  const char* tips[]={"Tap hat or Vertin    Interact","Tap / Double tap     Photo / Replay","Swipe sideways       Change film","Swipe up             Main menu","Hold idle 3s         Calibrate"};
  for(int i=0;i<5;i++)text(16,49+i*31,tips[i]);
  text(16,216,"Bottom right: Back");
 }else if(n==11){
  label(12,58,93,"Backlight");label(12,117,93,"Green tint");label(12,166,45,"Test");text(16,216,"Reset");
 }
}
void tools(int n){
 rect(9,9,128,26);text(15,14,n?"Print terminal":"Tools",137,0);
 if(n==0){
  label(22,134,128,"Arcane monitor");label(178,134,128,"Print terminal");
  label(12,213,200,"Select a tool");
 }else if(n==1){
  const char* items[]={"Signal","Storm","Field pass","Sketch","Print text","Settings"};
  for(int i=0;i<6;i++)label(58+151*(i%2),44+55*(i/2),98,items[i]);
 }
}
}
