// Draw in display coordinates, independent of LCD scan orientation.
constexpr int actorY=43;
uint32_t activity=0,nextEvent=0,glitch=0;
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
 for(int y=0;y<64;y++){
  const int row=k*64+y;
  const auto bits=Packed::pocketPool+8*Packed::pocketIndex[row];
  const auto mask=Packed::pocket_maskPool+8*Packed::pocket_maskIndex[row];
  for(int c=0;c<64;c++){
   const int x=cx-96+c*3;
   const uint8_t bit=128>>(c&7);
   if((mask[c>>3]&bit)&&x<320&&x>-3)
    rect(x,top+3*y,3,3,(bits[c>>3]&bit)?1:0);
  }
 }
}
void idleScene(){
 uint32_t now=millis(),t=now-uiTime;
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
 if(dissolve)rect(0,0,320,240,0);
 else memset(pixels,0,sizeof pixels);
 rect(12,24,296,2);rect(12,8,24,12);rect(14,10,20,8,0);rect(36,11,3,6);
 for(int i=0;i<3;i++)rect(16+i*6,11,4,6);
 for(int i=0;i<5;i++)rect(277+6*i,16-3*i,4,4+3*i);
 // All poses end at source row 57, including the bench legs.
 const int ground=actorY+58*3;
 for(int i=0;i<20;i++){
  int a=i*16,h=14+(i*17+i*i*3)%42;
  rect(a,198-h,15,h,4);
  if(i%4==0)rect(a+5,190-h,2,8,4);
  for(int j=5;j<h;j+=7)for(int u=0;u<3;u++)
   if((i+j+u*2)%5<2)rect(a+2+u*4,198-j,2,3,7);
 }
 for(int i=0;i<18;i++){
  int a=i*19,h=6+(i*i*5+3*i)%23;
  rect(a,201-h,19,h,2);
  for(int j=5;j<h;j+=6)rect(a+4,201-j,3,2,7);
 }
 for(int i=0;i<23;i++)rect((i*67)%320,206+i*13%33,3+i%9,1,4);
 const bool seated=k>=10&&k<=15;
 int radius=seated?64:46;
 rect(x-radius,ground-2,2*radius,5,4);
 rect(x-radius+12,ground+3,2*radius-24,2,4);
 rect(x-radius+18,ground,2*radius-36,2,1);
 if(k>=6&&k<=9)rect(x+24,ground,52,2,2);
 if(k==16||k==17||k==6||k==7||k==8||k==9){
  for(int i=0;i<39;i++){
   int a=(i*137+t/110)%312,b=33+(i*73+170-(t/(10+i%7))%170)%170;
   rect(a,b,2,5+i%6,2);
  }
 }
 sprite(k,x,actorY);
 if(int32_t(glitch-now)>0){
  for(int i=0;i<7;i++){
   int row=30+esp_random()%163;
   memmove(pixels+160*row+6,pixels+160*row,160*3-6);
  }
 }
}
void idleStart(){
 enter(IDLE);activity=uiTime;nextEvent=activity+33000;glitch=0;
}
void events(){
 uint32_t now=millis();
 if(now-uiTime>44500){uiTime=now;}
 if(!surprises||int32_t(now-nextEvent)<0||now-activity<14000)return;
 nextEvent=now+35000+esp_random()%32000;
 int n=esp_random()%100;
 if(n<3){
  filmReturn=IDLE;classic=false;restart();idleEvent=true;
 }else glitch=now+370;
}
