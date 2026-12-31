// GPL-3.0-only. Original SPF-I code by Zhuym07 / CkarFly. See TERMS.md for GPL 7(b), 7(c).
#include <Arduino.h>
#include <atomic>
#include <SPI.h>
#include <Preferences.h>
#include <driver/i2s.h>

#include "pages.h"
#include "pocket.h"
// Separate software bus for XPT2046. VSPI is dedicated to TF.
struct TouchBus {
 void begin(int,int,int,int){
  pinMode(25,OUTPUT);digitalWrite(25,LOW);pinMode(32,OUTPUT);pinMode(39,INPUT);
 }
 void beginTransaction(SPISettings){}
 void endTransaction(){}
 uint8_t transfer(uint8_t v){
  uint8_t r=0;
  for(int i=7;i>=0;--i){
   digitalWrite(32,(v>>i)&1);delayMicroseconds(1);
   digitalWrite(25,HIGH);r=(r<<1)|digitalRead(39);delayMicroseconds(1);digitalWrite(25,LOW);
  }return r;
 }
 uint16_t transfer16(uint16_t v){uint16_t r=transfer(v>>8);return (r<<8)|transfer(v);}
} touch;
bool classic=true;
struct Point {int x,y;};
int median3(int a,int b,int c){return a+b+c-min(a,min(b,c))-max(a,max(b,c));}
int pressure(Point* point=nullptr){
 touch.beginTransaction(SPISettings(1000000,MSBFIRST,SPI_MODE0));
 digitalWrite(33,LOW);
 touch.transfer(0xb1);
 int z1=touch.transfer16(0xc1)>>3;
 int z2=touch.transfer16(0x91)>>3;
 touch.transfer16(0x91);
 int x0=touch.transfer16(0xd1)>>3,y0=touch.transfer16(0x91)>>3;
 int x1=touch.transfer16(0xd1)>>3,y1=touch.transfer16(0x91)>>3;
 int x2=touch.transfer16(0xd0)>>3,y2=touch.transfer16(0)>>3;
 if(point)*point={median3(x0,x1,x2),median3(y0,y1,y2)};
 digitalWrite(33,HIGH);
 touch.endTransaction();
 return z1>0&&z1<4095&&z2>0&&z2<=4095 ? z1+4095-z2 : 0;
}


extern const int8_t sound[] asm("_binary_audio_bin_start");
SPIClass lcd(HSPI);
Preferences settings;
constexpr int CS=15,DC=2,BL=21,RED=4;
uint8_t pixels[38400],beam[601];
uint16_t strip[320*8], ramp[280], colors[8];
int last=-1,mode;
uint32_t epoch,pausedAt;
std::atomic<bool> photoMode{false};
bool pendingTap=false;
void togglePhoto(uint32_t now){
 if(photoMode){
  epoch+=now-pausedAt;
  last=-1;
  photoMode=false;
 }else{
  pausedAt=now;
  photoMode=true;
  digitalWrite(RED,HIGH);
 }
}

TaskHandle_t player=nullptr;
enum Screen {HOME,MENU,ARCHIVE,INBOX,IDLE,CAL,IDCARD,SCAN,OPTIONS,HELP,LCD_MENU,BT_MENU,ABOUT,PRINT_D1,FIELD_TOOLS};
Screen screen=HOME;
bool muted=false;
bool preferred=true;
bool continuous=false, idleEvent=false;
uint32_t uiTime=0,nextDraw=0,flashUntil=0;
constexpr uint8_t duties[]={51,102,153,204,255};
uint8_t brightness=4,greenLevel=0;
bool pwmReady=false;
void backlight(bool on){
 if(pwmReady)ledcWrite(0,on?duties[brightness]:0);
 else digitalWrite(BL,on?HIGH:LOW);
}
void setDisplay(uint8_t light,uint8_t green){
 if(light==brightness && green==greenLevel)return;
 brightness=light;greenLevel=green;
 backlight(true);
 settings.putUChar("lcdLook",green*5+light);
 nextDraw=0;
}

void cue(int length);
namespace Speaker {
 extern std::atomic<int> request;
 bool active();
}
void cue(int length){
 if(Speaker::active()){
  Speaker::request=muted?128:length;
  length=128;
 }
 if(player)xTaskNotify(player,muted?128:length,eSetValueWithOverwrite);
}
void enter(Screen s){
 pendingTap=false;photoMode=false;
 screen=s;uiTime=millis();nextDraw=0;
 cue(128);
 Serial.printf("screen=%d\n",s);
}
void rect(int x,int y,int w,int h,int c=1){
 if(x<0){w+=x;x=0;}
 w=min(320-x,w);
 if(w<=0)return;
 for(int j=max(0,y);j<min(y+h,240);j++){
  auto q=pixels+160*j+x/2;
  int n=w;
  if(x&1){*q=(*q&15)|(c<<4);q++;n--;}
  memset(q,17*c,n/2);
  if(n&1)q[n/2]=(q[n/2]&240)|c;
 }
}
void restart();
#include "idle.h"
bool englishUI=false;
inline const char* uiText(const char* zh,const char* en){return englishUI?en:zh;}
#include "reader.h"
#include "english.h"
namespace D1 {bool exclusive();}
#include "speaker.h"
#include "d1.h"
#include "about.h"
#include "scene.h"
const Point targets[]={{28,28},{292,28},{292,212},{28,212},{160,120}};
struct Mapping {
 float cx,cy,ax,ay,bx,by;
 Point map(Point p) const {
  float u=p.x-cx,v=p.y-cy;
  return {(int)roundf(160+ax*u+ay*v),(int)roundf(120+bx*u+by*v)};
 }
};
Mapping activeMap,candidate;
bool calibrated=false;
Point samples[5],tap;
int step=0,calError=0;
bool fit(){
 float x=0,y=0,ux=0,uy=0,vx=0,vy=0;
 for(int i=0;i<4;i++){
  float a=samples[i].x,b=samples[i].y;
  int h=targets[i].x>160?1:-1,k=targets[i].y>120?1:-1;
  x+=a;y+=b;ux+=h*a;uy+=h*b;vx+=k*a;vy+=k*b;
 }
 float det=ux*vy-uy*vx;
 if(fabsf(det)<1000000)return false;
 candidate={x/4,y/4,528*vy/det,-528*vx/det,-368*uy/det,368*ux/det};
 for(int i=0;i<5;i++){
  Point p=candidate.map(samples[i]);
  if(abs(p.x-targets[i].x)>14||abs(p.y-targets[i].y)>14)return false;
 }
 return true;
}
void startCal(){
 step=calError=0;cue(128);enter(CAL);
}
void recordPoint(Point p){
 samples[step++]=p;calError=0;uiTime=millis();nextDraw=0;
 Serial.printf("calibration %d/5 raw %d %d\n",step,p.x,p.y);
 if(step<5)return;
 step=0;
 if(!fit()){calError=2;return;}
 if(settings.putBytes((mode&1)?"xy7r":"xy7",&candidate,sizeof candidate)!=sizeof candidate){calError=3;return;}
 activeMap=candidate;calibrated=true;Serial.println("touch saved");restart();
}
void loadMap(){
 const char* key=(mode&1)?"xy7r":"xy7";
 calibrated=settings.isKey(key)&&settings.getBytesLength(key)==sizeof activeMap&&
  settings.getBytes(key,&activeMap,sizeof activeMap)==sizeof activeMap;
}
void drawCalibration(){
 int n=7+(calError?calError:(step==4));
 const uint8_t* bits=pages+n*9600;
 for(int i=0;i<38400;i++){
  int pair=bits[i/4]>>(6-2*(i%4));
  pixels[i]=((pair>>1)&1)|((pair&1)<<4);
 }
 EnglishUI::calibration(n);
 for(int i=0;i<5;i++)rect(116+18*i,87,i<=step?14:10,i<=step?5:2);
 Point p=targets[step];
 rect(p.x-16,p.y-1,33,3);rect(p.x-1,p.y-16,3,33);
 rect(p.x-6,p.y-6,13,13);rect(p.x-4,p.y-4,9,9,0);rect(p.x-1,p.y-1,3,3);
}
void backKey(){
 rect(224,210,88,28);
 Shelf::text(262,216,uiText("返回","Back"),308,0);
 rect(238,223,16,2,0);rect(252,217,2,7,0);
 for(int i=0;i<6;i++)rect(237+i,223-i,2,2,0),rect(237+i,223+i,2,2,0);
}
bool inBackKey(Point p){return p.x>=220 && p.y>=205;}
void goBack(){
 if(screen==SCAN){enter(FIELD_TOOLS);return;}
 if(screen==PRINT_D1){D1::back();return;}
 if(screen==INBOX)Shelf::back();
 else if(screen==MENU)idleStart();
 else if(screen==ABOUT||screen==BT_MENU||screen==LCD_MENU||screen==HELP)enter(OPTIONS);
 else enter(MENU);
}
void drawUI(){
 if(screen==FIELD_TOOLS){D1::sheet(0);backKey();return;}
 if(screen==PRINT_D1){D1::draw();if(!D1::busy()&&D1::mode!=D1::SizePanel)backKey();return;}
 if(screen==ABOUT){About::draw();backKey();return;}
 if(screen==BT_MENU){if(D1::exclusive()){memset(pixels,0,sizeof pixels);Shelf::title(uiText("蓝牙音箱","BT speaker"),"A2DP");Shelf::text(12,72,uiText("打印蓝牙正在使用","Printer is using Bluetooth."));Shelf::btn(12,121,296,48,uiText("重启后可切换到音箱","Restart to switch to speaker"));}else Speaker::draw();backKey();return;}
 if(screen==CAL){drawCalibration();return;}
 if(screen==IDLE){idleScene();return;}
 if(screen==INBOX){Shelf::draw();if(Shelf::state==Shelf::READ){rect(155,205,75,34,0);Shelf::btn(158,207,64,31,uiText("打印","Print"));}backKey();return;}
 int page=screen==MENU?0:screen==ARCHIVE?1:screen==SCAN?2:screen==IDCARD?3:screen==OPTIONS?4+muted:6;
 if(screen==LCD_MENU)page=11;
 if(screen==ARCHIVE && continuous)page=12;
 const auto bits=pages+page*9600;
 for(int i=0;i<38400;i++){
  int pair=bits[i/4]>>(6-2*(i%4));
  pixels[i]=((pair>>1)&1)|((pair&1)<<4);
 }
 uint32_t t=millis()-uiTime;
 if(englishUI)EnglishUI::page(page);
 if(screen==MENU||screen==OPTIONS)EnglishUI::switchLabel();
 if(screen==SCAN)monitor();

 backKey();
 if(screen==LCD_MENU){
  for(int row=0;row<2;row++){
   int x=108+40*(row?greenLevel:brightness),y=48+59*row;
   for(int j=y;j<y+43;j++)for(int i=x;i<x+35;i++)pixels[160*j+i/2]^=1<<((i&1)*4);
   rect(x,y+45,35,3);
  }
  const uint8_t swatch[]={1,3,2,5,4,7,0,0};
  for(int i=0;i<8;i++)rect(61+30*i,169,30,22,swatch[i]);
 }
 if(screen==OPTIONS){
  About::menu();
  rect(54,40,256,29,0);Shelf::text(58,47,muted?uiText("提示音 关","Sound off"):uiText("提示音 开","Sound on"),156);Shelf::btn(159,40,147,29,Speaker::active()?uiText("蓝牙已连接","BT connected"):uiText("蓝牙音箱","BT speaker"));
  rect(220,84,24,12);rect(222,86,20,8,0);rect(surprises?234:223,87,8,6);
 }
}
void playFilm(bool chosen){
 classic=preferred=chosen;settings.putBool("classic",preferred);restart();
}
void click(Point p){
 int x=p.x,y=p.y,row=(y-39)/33;
 if(screen==IDLE){
  if(y>205)enter(MENU);
  else if(abs(x-actorX)<81&&y>=actorY+34&&y<actorY+178)react(x,y);
  return;
 }
 if(screen==PRINT_D1&&D1::mode==D1::SizePanel){D1::tap(x,y);return;}
 if(inBackKey(p)){goBack();return;}
 if(screen==HOME)return;
 if(screen==FIELD_TOOLS){if(y>=39&&y<204){if(x<160){baseline();enter(SCAN);}else D1::open();}return;}
 if(screen==PRINT_D1){D1::tap(x,y);return;}
 if(screen==INBOX&&Shelf::state==Shelf::READ&&y>=205&&x>=158&&x<222){D1::fromBook();return;}
 if(screen==BT_MENU){if(D1::exclusive()){if(y>=121&&y<169)ESP.restart();}else Speaker::tap(x,y);return;}
 if(screen==INBOX){Shelf::click(x,y);return;}
 if(screen==LCD_MENU){
  if(y>204){if(x<128)setDisplay(4,0);}
  else if(x>=105 && x<305){
   uint8_t level=(x-105)/40;
   if(y>=41 && y<99)setDisplay(level,greenLevel);
   else if(y>=100 && y<158)setDisplay(brightness,level);
  }
  return;
 }
 if((screen==MENU||screen==OPTIONS)&&x>=206&&y<39){
  englishUI=!englishUI;settings.putBool("uiEn",englishUI);nextDraw=0;return;
 }
 if(screen==OPTIONS && y>=205){
  if(x>=About::left && x<About::right)enter(ABOUT);
  else if(x<104)idleStart();
  return;
 }
 if(y>204)return;
 if(screen==SCAN){baseline();return;}
 if(y<39||row>=5)return;
 if(screen==MENU){
  const Screen items[]={ARCHIVE,INBOX,FIELD_TOOLS,IDCARD,OPTIONS};
  if(row==1){Shelf::launch();return;}

  enter(items[row]);
 }else if(screen==ARCHIVE){
  if(row<2)playFilm(!row);else if(row==2)idleStart();
  else if(row==3){
   continuous=!continuous;
   settings.putBool("repeatFilm",continuous);
   nextDraw=0;
  }
 }
 else if(screen==OPTIONS){
  if(row==0 && x>=155){enter(BT_MENU);return;}
  if(row==0){muted=!muted;settings.putBool("mute",muted);cue(4096);}
  if(row==1){surprises=!surprises;settings.putBool("events",surprises);}
  if(row==2)startCal();
  if(row==3)enter(HELP);
  if(row==4)enter(LCD_MENU);
  nextDraw=0;
 }
}
void cmd(uint8_t c,int arg=-1){
 digitalWrite(DC,LOW);lcd.transfer(c);digitalWrite(DC,HIGH);
 if(arg>=0)lcd.transfer(arg);
}
uint32_t probe(uint8_t reg,int n){
 digitalWrite(CS,LOW);cmd(reg);
 lcd.transfer(0);
 uint32_t v=0;
 while(n--)v=(v<<8)|lcd.transfer(0);
 digitalWrite(CS,HIGH);return v;
}
void regWrite(uint8_t r,std::initializer_list<uint8_t> data){
 digitalWrite(CS,LOW);cmd(r);
 for(auto b:data)lcd.transfer(b);
 digitalWrite(CS,HIGH);
}
void report(){
 Serial.printf("ID04=%06x D3=%06x power=%02x madctl=%02x fmt=%02x\n",
  probe(4,3),probe(0xd3,3),probe(10,1),probe(11,1),probe(12,1));
}
// Manual presets also work on boards with no SDO connection.
enum PanelPreset : uint8_t { AUTO_LCD, ILI_STD, ST_STD, ILI_ALT, NATIVE_LCD, PANEL_COUNT };
uint8_t preset=AUTO_LCD;
bool reverseRows=false;
constexpr bool stSignature(uint32_t id){
 return (id&0xffff)==0x8552 || (id&0xffff)==0x8585;
}
constexpr bool selectST(uint8_t p,uint32_t a,uint32_t b,uint32_t d3){
 return p==ST_STD || (p==AUTO_LCD && (d3&0xffff)!=0x9341 &&
                      a==b && stSignature(a));
}
constexpr bool nativeLayout(uint8_t p,bool nativeGreen,bool swapGreen){
 return p==NATIVE_LCD || (p==AUTO_LCD && nativeGreen && !swapGreen);
}
static_assert(!selectST(AUTO_LCD,0xc0d9ff,0x40d9ff,0xffffff),"original CYD");
static_assert(selectST(AUTO_LCD,0x858552,0x858552,0),"ST ID");
static_assert(!selectST(AUTO_LCD,0x858552,0x858552,0x9341),"ILI ID");
static_assert(selectST(ST_STD,0,0,0) && !selectST(ILI_ALT,0xffffff,0xffffff,0xffffff),"blind selection");
static_assert(nativeLayout(AUTO_LCD,true,false) && !nativeLayout(AUTO_LCD,true,true)
 && !nativeLayout(AUTO_LCD,false,false) && !nativeLayout(AUTO_LCD,false,true),"GRAM layout");
void window(int w,int h){
 cmd(0x2a);lcd.write16(0);lcd.write16(w-1);
 cmd(0x2b);lcd.write16(0);lcd.write16(h-1);cmd(0x2c);
}
bool wide(uint8_t flags){
 regWrite(0x36,{flags});
 digitalWrite(CS,LOW);
 window(320,3);
 for(int i=0;i<640;i++)lcd.write16(i<240?0:i<320?0xf800:0x07e0);
 cmd(0x2b);lcd.write16(1);lcd.write16(2);
 digitalWrite(CS,HIGH);
 uint32_t c=probe(0x2e,3);
 Serial.printf("MADCTL=%02x row1=%06x (green=320)\n",flags,c);
 return (c&0x00c000)==0x00c000 && !(c&0xc000c0);
}
void panel(){
 backlight(false);
 lcd.beginTransaction(SPISettings(2000000,MSBFIRST,SPI_MODE0));
 regWrite(1,{});delay(160);
 report();
 uint32_t id=probe(4,3), id2=probe(4,3), d3=probe(0xd3,3);
 bool st=selectST(preset,id,id2,d3);
 Serial.printf("LCD preset=%u ID=%06x/%06x D3=%06x ST=%d\n",preset,id,id2,d3,st);
 if(st){
  regWrite(0x11,{});delay(150);
  regWrite(0xb2,{12,12,0,0x33,0x33});
  regWrite(0xb7,{0x35});regWrite(0xbb,{0x19});
  regWrite(0xc0,{0x2c});regWrite(0xc2,{1});regWrite(0xc3,{0x12});
  regWrite(0xc4,{0x20});regWrite(0xc6,{15});regWrite(0xd0,{0xa4,0xa1});
 }else if(preset==ILI_ALT){
  // Conservative DCS path for 9341V-compatible panels with factory tuning.
  // Leave factory power, VCOM and gamma values alone.
  regWrite(0x11,{});delay(180);
  regWrite(0x13,{});delay(20);
 }else{
  regWrite(0xef,{3,0x80,2});regWrite(0xcf,{0,0xc1,0x30});
  regWrite(0xed,{0x64,3,0x12,0x81});regWrite(0xe8,{0x85,0,0x78});
  regWrite(0xcb,{0x39,0x2c,0,0x34,2});regWrite(0xf7,{0x20});
  regWrite(0xea,{0,0});regWrite(0xc0,{0x23});regWrite(0xc1,{0x10});
  regWrite(0xc5,{0x3e,0x28});regWrite(0xc7,{0x86});
  regWrite(0xb1,{0,0x1b});regWrite(0xb6,{8,0x82,0x27});
  regWrite(0xf2,{0});regWrite(0x26,{1});
  regWrite(0x11,{});delay(150);
 }
 digitalWrite(CS,LOW);
 cmd(0x3a,0x55);
 digitalWrite(CS,HIGH);
 bool nativeWide=preset==AUTO_LCD && wide(0);
 bool swappedWide=preset==AUTO_LCD && wide(0x20);
 reverseRows=nativeLayout(preset,nativeWide,swappedWide);
 uint8_t flags=(reverseRows?0xc0:0x20)^(mode&1?0xc0:0)^(mode&4?8:0);
 if(!st && !reverseRows)flags^=8; // BGR glass on standard ILI modules
 Serial.printf("USB right, MADCTL=%02x reverseRows=%d\n",flags,reverseRows);
 digitalWrite(CS,LOW);
 cmd(0x36,flags);
 cmd((bool(mode&2)^st)?0x21:0x20);
 cmd(0x13);cmd(0x29);delay(100);
 digitalWrite(CS,HIGH);
 report();
 lcd.endTransaction();
}
uint16_t rgb(int r,int g,int b){
 return ((r&248)<<8)|((g&252)<<3)|(b>>3);
}
uint16_t tinted(int r,int g,int b){
 // Keep the original palette at level 1 and preserve dark ink contrast.
 int lift=(g>80?(g-80)*greenLevel/28:0);
 return rgb(r*(100-13*greenLevel)/100,min(255,g+lift),b*(100-17*greenLevel)/100);
}
void render(int f){
 if(screen!=HOME)drawUI();
 else {last=f;Film::draw(classic,f);}
 int ms=screen!=HOME?2000+(millis()-uiTime)%10000:classic?f*100:f*1000/30;
 bool inv=!classic&&ms>=260&&ms<1760&&(ms-260)%500<120;
 auto color=[inv](int r,int g,int b){return inv?tinted(181-r,249-g,101-b):tinted(r,g,b);};
 colors[1]=color(13,36,22);colors[2]=color(60,102,41);
 colors[3]=tinted(42,74,31);colors[4]=tinted(110,157,58);
 colors[5]=tinted(94,146,49);colors[6]=tinted(53,94,40);colors[7]=tinted(146,204,72);
 float power=.07f+.93f*constrain((ms-270)*.004f,0.f,1.f);
 for(int i=0;i<280;i++){
  float v=min(i,255)*power/255;
  ramp[i]=color(167*v,226*v,88*v);
 }
 int line=screen==INBOX||screen==PRINT_D1?299:f*117/30%300;
 if(screen==PRINT_D1){
  colors[4]=tinted(127,180,69);colors[5]=tinted(88,134,51);
  colors[6]=tinted(49,84,35);
 }
 lcd.beginTransaction(SPISettings(preset==AUTO_LCD?27000000:20000000,MSBFIRST,SPI_MODE0));
 digitalWrite(CS,LOW);
 window(320,240);
 for(int y=0;y<240;y+=8){
  for(int j=0;j<8;j++){
   int row=reverseRows?239-y-j:y+j;
   int pos=row*320,b=screen==PRINT_D1?0:beam[300+row-line];
   for(int x=0;x<320;x++,pos++){
    int k=(pixels[pos/2]>>((pos&1)*4))&7;
    int distance=(x-155)*(x-155)+(row-81)*(row-81);
    int shade=255-((distance*135+32768)>>16);
    if(!(row&1))shade-=(shade*18+500)/1000;
    strip[320*j+x]=k?colors[k]:ramp[shade+b];
   }
  }
  for(auto &v:strip)v=__builtin_bswap16(v);
  lcd.writeBytes((uint8_t*)strip,sizeof strip);
 }
 digitalWrite(CS,HIGH);
 lcd.endTransaction();
 static uint32_t next=0;
 if(millis()>=next){
  next=millis()+2000;
  lcd.beginTransaction(SPISettings(4000000,MSBFIRST,SPI_MODE0));
  Serial.printf("classic=%d frame=%d pressure=%d irq=%d heap=%u GRAM=%06x ",classic,f,pressure(),digitalRead(36),ESP.getFreeHeap(),probe(0x2e,3));
  report();lcd.endTransaction();
 }
}
void play(void*){
 uint16_t buf[256];
 while(true){
  int limit=ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
  for(int i=0;i<limit;){
   int incoming=ulTaskNotifyTake(pdTRUE,0);
   if(incoming){i=0;limit=incoming;}
   // Keep the DAC centred without consuming samples while the frame is frozen.
   if(photoMode || limit==128){
    for(auto &sample:buf)sample=0x8000;
    size_t n;i2s_write(I2S_NUM_0,buf,sizeof buf,&n,portMAX_DELAY);
    if(limit==128)break;
    continue;
   }
   int base=limit==4096?6400:0;
   for(int j=0;j<128;j++)buf[2*j]=buf[2*j+1]=(128+sound[base+i+j])<<8;
   size_t n;i2s_write(I2S_NUM_0,buf,sizeof buf,&n,portMAX_DELAY);
   i+=128;
  }
 }
}
void audioInit(){
 i2s_config_t cfg={};
 cfg.mode=(i2s_mode_t)(I2S_MODE_MASTER|I2S_MODE_TX|I2S_MODE_DAC_BUILT_IN);
 cfg.sample_rate=16000;cfg.bits_per_sample=I2S_BITS_PER_SAMPLE_16BIT;
 cfg.channel_format=I2S_CHANNEL_FMT_RIGHT_LEFT;
 cfg.communication_format=I2S_COMM_FORMAT_STAND_MSB;
 cfg.dma_buf_count=4;cfg.dma_buf_len=128;
 if(i2s_driver_install(I2S_NUM_0,&cfg,0,nullptr)!=ESP_OK)return;
 if(i2s_set_dac_mode(I2S_DAC_CHANNEL_LEFT_EN)!=ESP_OK)return;
 xTaskCreatePinnedToCore(play,"tones",3072,nullptr,3,&player,0);
}
void restart(){
 pendingTap=false;photoMode=false;
 idleEvent=false;screen=HOME;last=-1;epoch=millis();cue((classic?3:16)*16000);
 Serial.printf("replay classic=%d\n",classic);
}
// Plot only the new segment. Screen addressing is flipped on some CYDs.
void penLine(Point p,int radius){
 int x=D1::px<0?p.x:D1::px+8,y=D1::py<0?p.y:D1::py+26;
 int pad=max(radius,D1::lastRadius)+1;
 D1::stroke(p.x,p.y,radius);
 if(D1::px<0)return;
 int l=max(8,min(p.x,x)-pad),r=min(311,max(p.x,x)+pad);
 int t=max(26,min(p.y,y)-pad),b=min(185,max(p.y,y)+pad);
 int w=r-l+1,n=0;
 lcd.beginTransaction(SPISettings(preset==AUTO_LCD?27000000:20000000,MSBFIRST,SPI_MODE0));
 digitalWrite(CS,LOW);
 cmd(0x2a);lcd.write16(l);lcd.write16(r);
 cmd(0x2b);lcd.write16(reverseRows?239-b:t);lcd.write16(reverseRows?239-t:b);cmd(0x2c);
 for(int j=0;j<=b-t;j++){
  int row=reverseRows?b-j:t+j;
  for(int i=l;i<=r;i++){
   int shade=255-((((i-155)*(i-155)+(row-81)*(row-81))*135+32768)>>16);
   if(!(row&1))shade-=(shade*18+500)/1000;
   int inkLevel=D1::lcdInk(i-8,row-26);
   uint16_t c=inkLevel?colors[inkLevel]:
    (!D1::sketch&&row==157&&i>=12&&i<308&&(i-12)%6<2?colors[3]:ramp[shade]);
   strip[n++]=__builtin_bswap16(c);
  }
  if(n+w>2560||row==(reverseRows?t:b)){lcd.writeBytes((uint8_t*)strip,n*2);n=0;}
 }
 digitalWrite(CS,HIGH);lcd.endTransaction();
}
void gestures(){
 static bool raw=false,held=false,consumed=false,fromHome=false;
 static uint32_t sampled=0,changed=0,released=0,pressed=0;
 static Point first,tail,prev,buffer[7];
 static int count=0;

 uint32_t now=millis();
 bool pen=D1::signing();
 if(now-sampled<(pen?5:10))return;
 sampled=now;
 Point cur;
 int z=pressure(&cur);
 if(screen==PRINT_D1&&D1::mode==D1::SizePanel){
  static bool drag=false;
  bool down=z>(raw?65:125);
  if(down){
   if(cur.x<10||cur.y<10||cur.x>4085||cur.y>4085)return;
   Point a=activeMap.map(cur);
   if(!raw){first=a;pressed=now;drag=a.y>=96&&a.y<141;}
   raw=true;changed=now;tail=a;
   if(drag)D1::slide(a.x);
  }else if(raw&&now-changed>=35){
   raw=held=consumed=false;count=0;
   if(!drag&&changed-pressed>=10&&abs(first.x-tail.x)<46&&abs(first.y-tail.y)<32)D1::tap(first.x,first.y);
   drag=false;
  }
  return;
 }
 bool contact=z>(pen?(raw?65:125):(held?120:280));
 if(pen){
  static bool writing=false;
  static uint32_t lastInk=0;
  if(!raw&&!held)writing=false;
  if(cur.x<10||cur.y<10||cur.x>4085||cur.y>4085)contact=false;
  if(writing&&!contact&&now-lastInk<12)return;
  if(writing&&!contact){writing=false;D1::finishStroke();held=raw=consumed=false;count=0;return;}
  if(contact){
   Point q=activeMap.map(cur);
   if(!writing&&raw&&!held&&count&&now-changed>=4){
    Point start=activeMap.map(first);
    if(start.y>=25&&start.y<190&&abs(q.x-start.x)<52&&abs(q.y-start.y)<52){
     writing=true;D1::px=-1;penLine(start,D1::penRadius(z,true));
    }
   }
   if(writing){
    lastInk=now;
    int radius=D1::penRadius(z,D1::px<0);
    if(D1::px<0||q.x!=D1::px+8||q.y!=D1::py+26||radius!=D1::lastRadius)penLine(q,radius);
    return;
   }
  }
 }
 if(contact!=raw){raw=contact;changed=now;if(raw&&!held)count=0;}
 if(raw&&cur.x>10&&cur.y>10&&cur.x<4085&&cur.y<4085){
  if(count<7)buffer[count++]=cur;
  if(count==1)first=tail=prev=cur;
  if(count==3)first={median3(buffer[0].x,buffer[1].x,cur.x),median3(buffer[0].y,buffer[1].y,cur.y)};
  if(abs(cur.x-prev.x)<520&&abs(cur.y-prev.y)<520)tail=cur;
  prev=cur;
 }
 if(held&&raw&&!consumed&&screen!=CAL&&!D1::signing()&&now-pressed>=850){
  consumed=true;pendingTap=false;
  if(screen==HOME && calibrated){
   classic=preferred;fromHome=false;enter(ARCHIVE);
  }else if(!calibrated)startCal();
  else goBack();
 }
 if(held&&raw&&fromHome&&consumed&&now-pressed>=3000&&screen==MENU){
  fromHome=false;startCal();
 }
 if(raw!=held&&now-changed>=(raw?15:38)){
  held=raw;
  if(held){pressed=now;consumed=false;fromHome=screen==HOME||screen==IDLE;return;}
  if(consumed||count<2)return;
  int n=count/2;
  Point p=count<3?first:Point{median3(buffer[n-1].x,buffer[n].x,buffer[n+1].x),median3(buffer[n-1].y,buffer[n].y,buffer[n+1].y)};
  if(screen==CAL){pendingTap=false;recordPoint(p);return;}
  if(!calibrated){startCal();return;}
  Point a=activeMap.map(first),b=activeMap.map(tail);
  int dx=b.x-a.x,dy=b.y-a.y;
  bool home=screen==HOME||screen==IDLE;
  if(screen==INBOX&&Shelf::state==Shelf::READ&&abs(dx)>55&&abs(dx)>abs(dy)){
   Shelf::usedAt=now;Shelf::turn(dx<0);return;
  }
  if(home&&abs(dx)>55&&abs(dx)>abs(dy)){pendingTap=false;playFilm(!classic);return;}
  if(home&&dy<-43){pendingTap=false;enter(MENU);return;}
  tap=activeMap.map(p);
  if(screen==HOME&&inBackKey(tap)){pendingTap=false;goBack();return;}
  if(home&&screen==IDLE&&((abs(tap.x-actorX)<81&&tap.y>=actorY+34&&tap.y<actorY+178)||tap.y>205)){
   pendingTap=false;click(tap);return;
  }
  if(home){
   if(pendingTap&&now-released<430){pendingTap=false;restart();}
   else{
    pendingTap=true;released=now;
    if(screen==HOME)togglePhoto(now);
   }
  }else{pendingTap=false;click(tap);}
 }
 if(now-released>460&&!held)pendingTap=false;
}
void setup(){
 Serial.begin(115200);delay(200);Serial.println(About::version);
 for(int p:{4,16,17,33,5}){pinMode(p,OUTPUT);digitalWrite(p,HIGH);}
 pinMode(0,INPUT_PULLUP);pinMode(36,INPUT);
 pinMode(BL,OUTPUT);digitalWrite(BL,LOW);
 pinMode(DC,OUTPUT);pinMode(CS,OUTPUT);digitalWrite(CS,HIGH);
 settings.begin("spe1v4",false);englishUI=settings.getBool("uiEn",false);mode=settings.getUChar("mode",0)&7;
 preset=settings.getUChar("lcdPreset",AUTO_LCD);
 if(preset>=PANEL_COUNT)preset=AUTO_LCD;
 classic=preferred=settings.getBool("classic",true);
 surprises=settings.getBool("events",true);
 continuous=settings.getBool("repeatFilm",false);
 muted=settings.getBool("mute",false);
 uint8_t look=settings.getUChar("lcdLook",4);
 if(look<25){brightness=look%5;greenLevel=look/5;}
 pwmReady=ledcSetup(0,20000,8)>0;
 if(pwmReady){ledcWrite(0,0);ledcAttachPin(BL,0);}
 touch.begin(25,39,32,33);pressure();
 lcd.begin(14,12,13,15);
 panel();
 for(int i=-300;i<=300;i++)beam[i+300]=roundf(20.4f*expf(-i*i/529.f));
 Shelf::testLayout();audioInit();loadMap();if(calibrated)restart();else startCal();
}
void loop(){
 Speaker::tick();D1::tick();
 gestures();
 static uint32_t down=0;
 bool key=!digitalRead(0);
 if(D1::busy()){down=0;key=false;}if(key&&!down)down=millis();
 if(key && down && millis()-down>=4000)digitalWrite(RED,LOW);
 if(!key&&down){
  unsigned held=millis()-down;down=0;
  if(held>40&&screen==INBOX)Shelf::close();
  if(held>=4000){
   preset=(preset+1)%PANEL_COUNT;
   mode=0;settings.putUChar("mode",0);settings.putUChar("lcdPreset",preset);
   for(int i=0;i<=preset;++i){
    digitalWrite(RED,LOW);delay(90);digitalWrite(RED,HIGH);delay(110);
   }
   panel();loadMap();startCal();
  }
  else if(held>1200){mode=(mode+1)%8;settings.putUChar("mode",mode);panel();loadMap();startCal();}
  else if(held>40)startCal();
 }
 if(screen==INBOX)Shelf::tick();
 if(screen==CAL&&millis()-uiTime>120000)restart();
 if(screen==HOME && photoMode){
  uint32_t elapsed=millis()-pausedAt;
  uint32_t at=pausedAt-epoch;
  int f;
  if(classic){
   // Skip blank alarm flashes. After the alert, keep the portrait moving.
   f=at<2400 ? 5+(elapsed/100)%5 : 24+((at-2400+elapsed)%3200)/100;
  }else if(at<12000){
   // Two full pulse cycles, after the inverted startup flashes.
   f=75+((at+elapsed)%2500)*30/1000;
  }else{
   // Loop the fully typed message, rain and cursor.
   f=480+((at>=16000?at-16000:0)+elapsed)%4500*30/1000;
  }
  if(f!=last){render(f);backlight(true);}
  delay(1);return;
 }
 uint32_t t=millis()-epoch;
 if(screen==HOME&&t>=(classic?8800u:20500u)){
  if(continuous && !idleEvent){restart();t=0;}
  else {classic=preferred;idleStart();}
 }
 if(screen==IDLE)events();
 if(screen!=HOME){
  digitalWrite(RED,HIGH);
  if(screen==INBOX&&!Shelf::dirty){delay(2);return;}
  if(!nextDraw||(!D1::signing()&&!(screen==PRINT_D1&&D1::mode==D1::SizePanel)&&int32_t(millis()-nextDraw)>=0)){
   nextDraw=millis()+(screen==IDLE||screen==SCAN?66:150);render(0);backlight(true);
  }
  delay(1);return;
 }
 digitalWrite(RED,!(t>=400&&t<2000&&(t-400)%700<143));
 t=millis()-epoch;
 int f=classic?(t<2400?t/100:24+((t-2400)%3200)/100):
    (t<16000?t*30/1000:480+((t-16000)%4500)*30/1000);
 if(f!=last){render(f);backlight(true);}
 delay(1);
}
