// Draw in display coordinates, independent of LCD scan orientation.
int actorX=160,actorY=30,face=0,reply=0,pokes=0,route=0;
uint32_t reacted=0,lastTap=0,activity=0,nextEvent=0,glitch=0;
bool surprises=true;
int ambient=0,light=0;
uint8_t history[145];
void baseline(){
 ambient=light=analogRead(34);memset(history,122,sizeof history);
}
void monitor(){
 light=(3*light+analogRead(34))/4;
 int delta=abs(light-ambient);
 rect(125,53,constrain(2+delta/20,2,64),8);
 memmove(history,history+1,144);
 float phase=(millis()%60000)*.016f;
 history[144]=122+int((4+min(delta/20,33))*sinf(phase)+4*cosf(phase*2.1f));
 for(int i=1;i<145;i++){
  int a=history[i-1],b=history[i];
  rect(14+2*i,min(a,b),2,abs(a-b)+2);
 }
}
void sprite(int k,int cx,int top){
 const uint8_t *bits=sprites+k*512;
 for(int i=0;i<4096;i++){
  int x=cx-96+(i%64)*3;
  if(x>=0&&x<=317&&(bits[i>>3]&(128>>(i&7))))rect(x,top+3*(i/64),3,3);
 }
}
void idleScene(){
 uint32_t now=millis(),t=now-uiTime,r=now-reacted;
 int step=(t/150)%4;
 int k=t%3700<170?1:0;
 int x=160;
 if(t<2700)k=t%3700<170?1:0;
 else if(t<5200)k=t<3500?2:t<3900?0:3;
 else if(t<11100){
  k=6+step;
  int u=t-5200;
  x=u<1400?160+u/7:u<1800?380:u<3500?-85+(u-1800)*245/1700:160;
  if(u>=3500)k=u<4400?4:0;
 }else if(t<16300)k=10+(t%2400>1250);
 else if(t<22200)k=12+(t%2200>1730);
 else if(t<28200)k=16+(step==2);
 else if(t<30400)k=t<29600?4:0;
 else k=14+(t/920)%2;
 if(reply&&r<2300){
  x=face;
  k=reply==3?(r<470?18:r<1950?5:2):reply==2?(r<300?18:r<1330?4:0):(r<1000?19:r<1600?3:0);
 }else reply=0;
 actorX=x;
 memset(pixels,0,sizeof pixels);
 rect(12,24,296,2);rect(12,8,24,12);rect(14,10,20,8,0);rect(36,11,3,6);
 for(int i=0;i<3;i++)rect(16+i*6,11,4,6);
 for(int i=0;i<5;i++)rect(277+6*i,16-3*i,4,4+3*i);
 for(int i=0;i<45;i++){
  int a=10+i*7,h=3+(i*17+i*i*3)%25;
  if(abs(a-x)>86){rect(a,204-h,7,h,3);rect(a+1,205-h,2,2,4);}
 }
 rect(10,204,300,2);rect(139,227,42,2);
 for(int i=0;i<6;i++){rect(159-2*i,212+2*i,3,2);rect(159+2*i,212+2*i,3,2);}
 if(k==16||k==17||k==6||k==7||k==8||k==9){
  for(int i=0;i<39;i++){
   int a=(i*137+t/110)%312,b=33+(i*73+170-(t/(10+i%7))%170)%170;
   if(abs(a-x)>93||b<actorY)rect(a,b,2,5+i%6,2);
  }
 }
 sprite(k,x,actorY);
 if(int32_t(glitch-now)>0){
  for(int i=0;i<7;i++){
   int row=30+esp_random()%163;
   memmove(pixels+320*row+12,pixels+320*row,320*3-12);
  }
 }
}
void react(int x,int y){
 uint32_t now=millis();
 pokes=now-lastTap<850?pokes+1:1;
 lastTap=reacted=activity=now;face=constrain(actorX,76,238);
 reply=pokes>=3?3:y<actorY+60?2:1;
 if(pokes>=3)pokes=0;
 uiTime=now;nextDraw=0;
}
void idleStart(){
 enter(IDLE);actorX=160;reply=pokes=0;activity=millis();nextEvent=activity+33000;
}
void events(){
 uint32_t now=millis();
 if(now-uiTime>44500){uiTime=now;}
 if(!surprises||int32_t(now-nextEvent)<0||now-activity<14000)return;
 nextEvent=now+35000+esp_random()%32000;
 int n=esp_random()%100;
 if(n<3){
  classic=false;restart();idleEvent=true;
 }else glitch=now+370;
}
