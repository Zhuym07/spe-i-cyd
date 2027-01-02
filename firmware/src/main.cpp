// GPL-3.0-only. Original SPF-I code by Zhuym07 / CkarFly. See TERMS.md for GPL 7(b), 7(c).
#include <Arduino.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
void restartNotice();
bool rescueError=false;
void startRescue(bool card){
 auto r=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,"rescue");
 Preferences prefs;
 rescueError=true;
 if(!r||r->address!=0x2b0000||r->size!=0x108000||!prefs.begin("spfOta",false))return;
 bool ok=prefs.putBool("card",card);
 prefs.end();
 if(ok&&esp_ota_set_boot_partition(r)==ESP_OK)restartNotice();
}
#include <atomic>
#include <SPI.h>
#include <Preferences.h>
#include <driver/i2s.h>

#include "packed.h"
#include "cues.h"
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



#include "../../shared/display.h"
Preferences settings;

uint8_t pixels[38400],beam[601];
constexpr int stripRows=4;
static_assert(240%stripRows==0);
uint16_t strip[320*stripRows], ramp[280], colors[8];
int last=-1;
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
enum Screen {HOME,MENU,ARCHIVE,INBOX,IDLE,CAL,IDCARD,SCAN,OPTIONS,HELP,LCD_MENU,BT_MENU,ABOUT,PRINT_D1,SPLASH,SYSTEM_UPDATE,SOUND_MENU,SAVER_MENU,LINK20,NOTIFY,LINK_SWITCH,ALERTS,REBOOT_UI,NET_MENU,CLOCK_SET};
enum Saver : uint8_t {StreetView,ClassicView,StormView,ClockView};
uint8_t saver=StreetView;
Screen screen=HOME;
bool muted=false;
bool preferred=true,bootFilm=false,showIdleTip=false,showFilmTip=false;
Screen filmReturn=IDLE;
bool calibrationFromSettings=false;
bool continuous=false, idleEvent=false;
uint32_t uiTime=0,nextDraw=0,flashUntil=0;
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
uint32_t menuActivity=0;
bool guardMenuTap=false;
void enter(Screen s){
 guardMenuTap=s==MENU&&screen==IDLE;
 if(s==MENU)menuActivity=millis();
 pendingTap=false;photoMode=false;
 screen=s;uiTime=millis();nextDraw=0;
 cue(128);
 Serial.printf("screen=%d\n",s);
}
// During screen-saver entry, retain unrevealed pixels in the existing framebuffer.
// Each 2x2 tile changes once. The top-to-bottom bias softens the checker pattern.
static int dissolve=0;
static const uint8_t bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
void rect(int x,int y,int w,int h,int c=1){
 if(x<0){w+=x;x=0;}
 w=min(320-x,w);
 if(w<=0)return;
 for(int j=max(0,y);j<min(y+h,240);j++){
  if(dissolve){
   const auto &ranks=bayer[(j>>1)&3];
   for(int i=x;i<x+w;){
    int col=i>>1;
    if(dissolve>ranks[col&3]+j/30){
     auto &v=pixels[160*j+col];
     if(i&1)v=(v&15)|(c<<4);
     else if(i+1<x+w)v=17*c;
     else v=(v&240)|c;
    }
    i=(col+1)*2;
   }
   continue;
  }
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
#include "restart_ui.h"
#include "speaker.h"
#include "../../shared/join.h"
static void joinScreen(const char *title){
 memset(pixels,0,sizeof pixels);
 Shelf::title(title,"SPF-I");
 Join::draw(englishUI,[](int x,int y,int w,int h){rect(x,y,w,h);},
  [](int x,int y,const char *s){Shelf::text(x,y,s,320);});
 Shelf::text(12,215,uiText("五分钟后关闭","Closes in 5 min"),216);
}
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
void finishCalibration(){
 if(calibrationFromSettings)enter(OPTIONS);
 else idleStart();
}
void startCal(){
 calibrationFromSettings=screen==OPTIONS;
 step=calError=0;cue(128);enter(CAL);
}
void recordPoint(Point p){
 samples[step++]=p;calError=0;uiTime=millis();nextDraw=0;
 Serial.printf("calibration %d/5 raw %d %d\n",step,p.x,p.y);
 if(step<5)return;
 step=0;
 if(!fit()){calError=2;return;}
 if(settings.putBytes((mode&1)?"xy7r":"xy7",&candidate,sizeof candidate)!=sizeof candidate){calError=3;return;}
 activeMap=candidate;calibrated=true;Serial.println("touch saved");finishCalibration();
}
void loadMap(){
 const char* key=(mode&1)?"xy7r":"xy7";
 calibrated=settings.isKey(key)&&settings.getBytesLength(key)==sizeof activeMap&&
  settings.getBytes(key,&activeMap,sizeof activeMap)==sizeof activeMap;
}
void drawCalibration(){
 int n=7+(calError?calError:(step==4));
 Packed::page(Packed::pagesPool,Packed::pagesIndex,n,pixels);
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
#include "link20.h"
#include "notify.h"
#include "link_switch.h"
void Reboot::tap(int x,int y){
 if(running||y<144||y>=192)return;
 if(x>=12&&x<152){cancel();return;}
 if(x<165||x>=308)return;
 if(reason==Online||reason==CardUpdate){
  startRescue(reason==CardUpdate);cancel();return;
 }
 if(reason==Recovery&&Notify::st)Notify::rememberMode(0);
 if(reason==ToAudio&&settings.putUChar("linkNext",LinkSwitch::Audio)!=1){cancel();return;}
 restartNotice();
}
#include "desk_clock.h"
#include "net_time.h"
void goBack(){
 if(screen==CLOCK_SET){enter(NET_MENU);return;}
 if(screen==NET_MENU){NetTime::back();return;}
 if(screen==REBOOT_UI){Reboot::cancel();return;}
 if(screen==LINK_SWITCH){LinkSwitch::cancel();return;}
 if(screen==ALERTS){Notify::backList();return;}
 if(screen==NOTIFY){Notify::forgetAsk=false;auto target=Notify::returnTo;Notify::returnTo=OPTIONS;if(target==IDLE)idleStart();else enter(target);return;}
 if(screen==LINK20){Link20::back();return;}
 if(screen==HOME){classic=preferred;if(filmReturn==ARCHIVE)enter(ARCHIVE);else idleStart();return;}
 if(screen==SYSTEM_UPDATE||screen==SOUND_MENU||screen==SAVER_MENU){enter(OPTIONS);return;}
 if(screen==BT_MENU){enter(SOUND_MENU);return;}
 if(screen==PRINT_D1){D1::back();return;}
 if(screen==INBOX)Shelf::back();
 else if(screen==MENU)idleStart();
 else if(screen==ABOUT||screen==LCD_MENU||screen==HELP)enter(OPTIONS);
 else enter(MENU);
}
#include "navigation.h"
void drawUI(){
 if(screen==REBOOT_UI){Reboot::draw();return;}
 if(screen==LINK_SWITCH){LinkSwitch::draw();return;}
 if(screen==ALERTS){Notify::drawList();return;}
 if(screen==NOTIFY){Notify::draw();return;}
 if(screen==LINK20){Link20::draw();return;}
 if(screen==CLOCK_SET){Desk::draw();return;}
 if(screen==NET_MENU){NetTime::draw();backKey();return;}
 if(screen==SYSTEM_UPDATE){
  memset(pixels,0,sizeof pixels);
  Shelf::title(uiText("系统更新","System update"),"V19");
  Shelf::text(12,45,uiText("在线更新","Online update"));
  Shelf::text(12,70,uiText("重启后用手机相机扫码","Scan with your phone after restart"));
  Shelf::text(12,102,rescueError?uiText("无法启动恢复程序","Recovery unavailable"):uiText("请保持供电，更新时勿关机","Keep power connected"));
  Shelf::btn(12,131,142,50,uiText("在线更新","Online"));
  Shelf::btn(164,131,144,50,uiText("TF 卡更新","TF card"));
  Shelf::text(12,211,"/SPFI.UPD");
  backKey();return;
 }

 if(screen==SPLASH){Navigation::splash();return;}
 if(Navigation::active()){Navigation::draw();return;}
 if(screen==PRINT_D1){D1::draw();if(!D1::busy()&&D1::mode!=D1::SizePanel)backKey();return;}
 if(screen==ABOUT){About::draw();Shelf::text(16,213,NetTime::serial);backKey();return;}
 if(screen==BT_MENU){if(D1::exclusive()){memset(pixels,0,sizeof pixels);Shelf::title(uiText("蓝牙音箱","BT speaker"),"A2DP");Shelf::text(12,72,uiText("打印蓝牙正在使用","Printer is using Bluetooth."));Shelf::btn(12,121,296,48,uiText("重启后可切换到音箱","Restart to switch to speaker"));}else Speaker::draw();backKey();return;}
 if(screen==CAL){drawCalibration();return;}
 if(screen==IDLE){
  uint32_t elapsed=millis()-activity;
  dissolve=elapsed<506?1+elapsed/22:0;
  if(saver==StreetView)idleScene();
  else if(saver==ClockView){dissolve=0;Desk::draw();}
  else{
   // Hold the display stage without starting the film soundtrack or its intro.
   if(dissolve)rect(0,0,320,240,0);
   else memset(pixels,0,sizeof pixels);
   if(saver==ClassicView)Film::portrait(24+(elapsed/100)%32);
   else Film::storm(480+(elapsed%4500)*30/1000);
  }
  dissolve=0;
  if(elapsed>=506&&saver!=ClockView)Navigation::hint(false);
  return;
 }
 if(screen==INBOX){Shelf::draw();if(Shelf::state==Shelf::READ){rect(155,205,75,34,0);Shelf::btn(158,207,64,31,uiText("打印","Print"));}backKey();return;}
 int page=screen==SCAN?2:screen==IDCARD?3:11;
 Packed::page(Packed::pagesPool,Packed::pagesIndex,page,pixels);
 uint32_t t=millis()-uiTime;
 if(englishUI)EnglishUI::page(page);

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

}
void playFilm(bool chosen){
 if(screen!=HOME)filmReturn=screen==ARCHIVE?ARCHIVE:IDLE;
 classic=preferred=chosen;settings.putBool("classic",preferred);restart();
}
void click(Point p){
 int x=p.x,y=p.y;
 if(screen==IDLE){enter(MENU);return;}
 if((screen==PRINT_D1||Link20::inPad())&&D1::mode==D1::SizePanel){D1::tap(x,y);return;}
 if(Link20::inPad()&&!inBackKey(p)){Link20::tapPad(x,y);return;}
 if(screen==REBOOT_UI){Reboot::tap(x,y);return;}
 if(inBackKey(p)){goBack();return;}
 if(screen==LINK_SWITCH){LinkSwitch::tap(x,y);return;}
 if(screen==ALERTS){Notify::listTap(x,y);return;}
 if(screen==NOTIFY){Notify::tap(x,y);return;}
 if(screen==LINK20){Link20::tap(x,y);return;}
 if(screen==NET_MENU){NetTime::tap(x,y);return;}
 if(Navigation::active()){Navigation::tap(x,y);return;}
 if(screen==SYSTEM_UPDATE){
  if(y>=131&&y<181&&((x>=12&&x<154)||(x>=164&&x<308)))Reboot::ask(x>=164?Reboot::CardUpdate:Reboot::Online);
  return;
 }
 if(screen==HOME)return;
 if(screen==PRINT_D1){D1::tap(x,y);return;}
 if(screen==INBOX&&Shelf::state==Shelf::READ&&y>=205&&x>=158&&x<222){if(NetTime::running){NetTime::cancel=true;return;}if(!LinkSwitch::request(LinkSwitch::Book))D1::fromBook();return;}
 if(screen==BT_MENU){if(D1::exclusive()){if(y>=121&&y<169)Reboot::ask(Reboot::ToAudio);}else Speaker::tap(x,y);return;}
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
 if(screen==SCAN&&y<205)baseline();
}
uint16_t rgb(int r,int g,int b){
 return ((r&248)<<8)|((g&252)<<3)|(b>>3);
}
uint16_t tinted(int r,int g,int b){
 // Keep the original palette at level 1 and preserve dark ink contrast.
 int lift=(g>80?(g-80)*greenLevel/28:0);
 return rgb(r*(100-13*greenLevel)/100,min(255,g+lift),b*(100-17*greenLevel)/100);
}
static uint32_t frameCount=0;
void render(int f){
 if(screen!=HOME)drawUI();
 else {last=f;Film::draw(classic,f);Navigation::hint(true);}
 uint32_t age=millis()-Link20::alarm;
 if(Link20::unread&&age<1800&&(screen==MENU||screen==IDLE||
    (screen==LINK20&&(Link20::page==Link20::Desk||Link20::page==Link20::Mobile)))){
  int x=278+(age<300?(300-age)/8:age>1500?(age-1500)/8:0);
  int y=11;
  if(x<=289){
   rect(x-3,y-3,34,22);rect(x,y,28,16,0);rect(x+2,y+2,24,12);
   for(int i=0;i<7;i++){rect(x+2*i,y+i,2,2,0);rect(x+26-2*i,y+i,2,2,0);}
   if(age>480&&age<1230){rect(x+5,y-5,18,10,0);rect(x+8,y-2,12,1);rect(x+8,y+1,8,1);}
  }
 }
 Notify::banner();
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
 if(((screen==IDLE&&saver==ClockView)||screen==CLOCK_SET)){
  // Reuse the LCD ramp and ink so the clock follows the green setting.
  colors[2]=ramp[255];
  colors[3]=colors[4];colors[4]=colors[7];
  colors[5]=colors[6];colors[6]=colors[1];colors[7]=colors[3];
 }
 int line=screen==INBOX||screen==PRINT_D1?299:f*117/30%300;
 if(screen==PRINT_D1){
  colors[4]=tinted(127,180,69);colors[5]=tinted(88,134,51);
  colors[6]=tinted(49,84,35);
 }
 bool qrVisible=Join::modules&&((screen==NET_MENU&&NetTime::ap)||(screen==PRINT_D1&&D1::mode==D1::Phone));
 lcd.beginTransaction(SPISettings(preset==AUTO_LCD?27000000:20000000,MSBFIRST,SPI_MODE0));
 digitalWrite(CS,LOW);
 window(320,240);
 for(int y=0;y<240;y+=stripRows){
  for(int j=0;j<stripRows;j++){
   int row=reverseRows?239-y-j:y+j;
   int pos=row*320,b=screen==PRINT_D1||screen==LINK20?0:beam[300+row-line];
   for(int x=0;x<320;x++,pos++){
    int k=(pixels[pos/2]>>((pos&1)*4))&7;
    int distance=(x-155)*(x-155)+(row-81)*(row-81);
    int shade=255-((distance*135+32768)>>16);
    if(!(row&1))shade-=(shade*18+500)/1000;
    if(screen==LINK20&&Link20::page==Link20::Mobile&&Link20::qrN&&x>=4&&x<168&&row>=34&&row<198){
     strip[320*j+x]=k?0:0xffff;continue;
    }
    bool code=qrVisible&&unsigned(x-Join::left)<Join::box&&unsigned(row-Join::top)<Join::box;
    strip[320*j+x]=code?(k?0:0xffff):(k?colors[k]:ramp[shade+b]);
   }
  }
  for(auto &v:strip)v=__builtin_bswap16(v);
  lcd.writeBytes((uint8_t*)strip,sizeof strip);
 }
 digitalWrite(CS,HIGH);
 lcd.endTransaction();
 ++frameCount;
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
   for(int j=0;j<128;j++)buf[2*j]=buf[2*j+1]=(128+Cues::sample(base+i+j))<<8;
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
  if(n+w>int(sizeof(strip)/sizeof(strip[0]))||row==(reverseRows?t:b)){lcd.writeBytes((uint8_t*)strip,n*2);n=0;}
 }
 digitalWrite(CS,HIGH);lcd.endTransaction();
}
void gestures(){
 static bool raw=false,held=false,consumed=false;
 static Screen origin=HOME;
 static uint32_t sampled=0,changed=0,released=0,pressed=0;
 static Point first,tail,prev,buffer[7];
 static int count=0;

 uint32_t now=millis();
 bool pen=D1::signing()||Link20::drawing();
 if(now-sampled<(pen?5:10))return;
 sampled=now;
 Point cur;
 int z=pressure(&cur);
 if((screen==PRINT_D1||Link20::inPad())&&D1::mode==D1::SizePanel){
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
 if(screen==MENU&&(contact||held))menuActivity=now;
 if(contact!=raw){raw=contact;changed=now;if(raw&&!held)count=0;}
 if(raw&&cur.x>10&&cur.y>10&&cur.x<4085&&cur.y<4085){
  if(count<7)buffer[count++]=cur;
  if(count==1)first=tail=prev=cur;
  if(count==3)first={median3(buffer[0].x,buffer[1].x,cur.x),median3(buffer[0].y,buffer[1].y,cur.y)};
  if(abs(cur.x-prev.x)<520&&abs(cur.y-prev.y)<520)tail=cur;
  prev=cur;
 }
 if(held&&raw&&!consumed&&origin==screen&&
    (screen!=IDLE||saver==ClockView)&&screen!=CAL&&screen!=SPLASH&&
    !D1::signing()&&!Link20::drawing()&&now-pressed>=850&&count>=2&&
    abs(activeMap.map(tail).x-activeMap.map(first).x)<32&&
    abs(activeMap.map(tail).y-activeMap.map(first).y)<32){
  consumed=true;pendingTap=false;
  if(!calibrated)startCal();
  else goBack();
 }
 if(raw!=held&&now-changed>=(raw?15:38)){
  held=raw;
  if(held){
   origin=screen;pressed=now;consumed=guardMenuTap&&now-uiTime<300;
   if(screen==SPLASH){consumed=true;idleStart();}
   return;
  }
  if(consumed||count<2||screen!=origin)return;
  int n=count/2;
  Point p=count<3?first:Point{median3(buffer[n-1].x,buffer[n].x,buffer[n+1].x),median3(buffer[n-1].y,buffer[n].y,buffer[n+1].y)};
  if(screen==CAL){pendingTap=false;recordPoint(p);return;}
  if(!calibrated){startCal();return;}
  Point a=activeMap.map(first),b=activeMap.map(tail);
  int dx=b.x-a.x,dy=b.y-a.y;
  if(Notify::touch(a,dx,dy))return;
  if(screen==ALERTS&&max(abs(dx),abs(dy))>30){Notify::turnList((abs(dx)>abs(dy)?dx:dy)<0?1:-1);return;}
  bool home=screen==HOME||screen==IDLE;
  if(screen==INBOX&&Shelf::state==Shelf::READ&&abs(dx)>55&&abs(dx)>abs(dy)){
   Shelf::usedAt=now;Shelf::turn(dx<0);return;
  }
  if(screen==CLOCK_SET){
  if(abs(dx)<30&&abs(dy)<30)Desk::press(b.x,b.y);
  return;
 }
 if(home&&abs(dx)>55&&abs(dx)>abs(dy)){pendingTap=false;playFilm(!classic);return;}
  if(abs(dy)>42&&abs(dy)>abs(dx)){
   if(Navigation::active()){Navigation::turn(dy<0?1:-1);return;}
   if(screen==HOME){if(dy>0)goBack();else enter(MENU);return;}
   if(screen==IDLE){if(dy<0)enter(MENU);return;}
  }
  if(Navigation::active()&&(abs(dx)>34||abs(dy)>24))return;
  tap=activeMap.map(p);
  if(screen==IDLE){
   if(now-pressed<850)click(tap);
   else if(saver==ClockView)enter(MENU);
   return;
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
#include <esp_timer.h>
// Arduino-ESP32 normally confirms before setup. Confirm only after a live UI trial.
extern "C" bool verifyRollbackLater(){return true;}
static std::atomic<uint32_t> beat{0};
static esp_timer_handle_t guard;
static bool stable=false;
static uint32_t trialStart=0;
static void watchTrial(void*){
 if(uint32_t(millis()-beat.load())>15000)esp_restart();
}
static bool autoChecked=false;
void setup(){
 beat=millis();
 esp_timer_create_args_t args={};
 args.callback=watchTrial;args.name="lab-start";
 ESP_ERROR_CHECK(esp_timer_create(&args,&guard));
 ESP_ERROR_CHECK(esp_timer_start_periodic(guard,500000));

 Serial.begin(115200);delay(200);Serial.println(About::version);Identity::init();
 for(int p:{4,16,17,33,5}){pinMode(p,OUTPUT);digitalWrite(p,HIGH);}
 pinMode(0,INPUT_PULLUP);pinMode(36,INPUT);
 pinMode(BL,OUTPUT);digitalWrite(BL,LOW);
 pinMode(DC,OUTPUT);pinMode(CS,OUTPUT);digitalWrite(CS,HIGH);
 settings.begin("spe1v4",false);englishUI=settings.getBool("uiEn",false);classic=preferred=settings.getBool("classic",true);
 saver=settings.getUChar("saver",StreetView);
 if(saver>ClockView)saver=StreetView;
 surprises=settings.getBool("events",false);
 Serial.printf("Saver=%u events=%d\n",saver,surprises);
 bootFilm=settings.getBool("bootFilm",false);
 showIdleTip=!settings.getBool("idleHint",false);
 showFilmTip=!settings.getBool("filmHint",false);
 continuous=settings.getBool("repeatFilm",false);
 muted=settings.getBool("mute",false);
 touch.begin(25,39,32,33);pressure();
 initLCD(settings);NetTime::init();
 if(saver==ClockView&&NetTime::profile.sync)NetTime::due=millis()+1200;
 for(int i=-300;i<=300;i++)beam[i+300]=roundf(20.4f*expf(-i*i/529.f));
 Shelf::testLayout();audioInit();loadMap();if(LinkSwitch::resume()){autoChecked=true;return;}if(!calibrated)startCal();else if(saver==ClockView)idleStart();else enter(SPLASH);
}
void loop(){
 if(!stable){
  beat=millis();
  if(!trialStart)trialStart=millis();
  if(millis()-trialStart>=10000&&frameCount>=3){
   esp_ota_img_states_t state;
   if(esp_ota_get_state_partition(esp_ota_get_running_partition(),&state)==ESP_OK&&state==ESP_OTA_IMG_PENDING_VERIFY)
    ESP_ERROR_CHECK(esp_ota_mark_app_valid_cancel_rollback());
   auto rtc=(volatile uint32_t*)0x50001ff0;
   rtc[1]=0;rtc[2]=~0U;
   stable=true;esp_timer_stop(guard);
   Serial.println("SPFI startup confirmed");
  }else if(millis()-trialStart>30000)esp_restart();
 }

 if(!autoChecked&&calibrated&&screen!=CAL&&screen!=SPLASH){
  // Give an offline clock one bounded sync attempt before restoring Bluetooth.
  bool waitForClock=screen==IDLE&&saver==ClockView&&NetTime::profile.sync&&
    Desk::seconds()<0&&millis()-uiTime<4500&&int32_t(NetTime::due-millis())<5000;
  if(!NetTime::running&&!waitForClock){
   autoChecked=true;
   if(!Notify::st&&!Link20::on&&!NetTime::ap)Notify::resumeLink();
  }
 }
 Link20::tick();Notify::tick();
 Speaker::tick();D1::tick();NetTime::tick();
 gestures();
 if(screen==MENU&&!Notify::visible()&&millis()-menuActivity>=60000)idleStart();
 static uint32_t down=0;
 bool key=!digitalRead(0);
 if(D1::busy()){down=0;key=false;}if(key&&!down)down=millis();
 if(key && down && millis()-down>=4000)digitalWrite(RED,LOW);
 if(!key&&down){
  unsigned held=millis()-down;down=0;
  if(held>40&&Link20::inPad())Link20::finishPad();
  if(held>40&&Link20::phone)Link20::endPhone();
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
 if(screen==CAL&&calibrated&&millis()-uiTime>120000)finishCalibration();
 if(screen==SPLASH&&millis()-uiTime>=1500){
  if(bootFilm&&saver!=ClockView){filmReturn=IDLE;restart();}else idleStart();
 }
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
 if(screen==IDLE&&saver==StreetView&&!Notify::visible())events();
 if(screen!=HOME){
  digitalWrite(RED,!(Notify::visible()&&millis()-Notify::shownAt<2100&&(millis()-Notify::shownAt)%700<145));
  if(screen==INBOX&&!Shelf::dirty){delay(2);return;}
  if(!nextDraw||(!D1::signing()&&!Link20::drawing()&&!((screen==PRINT_D1||Link20::inPad())&&D1::mode==D1::SizePanel)&&int32_t(millis()-nextDraw)>=0)){
   bool desk=((screen==IDLE&&saver==ClockView)||screen==CLOCK_SET)&&millis()-activity>=506;
   nextDraw=millis()+(Notify::visible()?35:desk?250:(screen==IDLE||screen==SCAN?66:150));render(0);backlight(true);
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
