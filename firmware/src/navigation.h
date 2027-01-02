#pragma once
void playFilm(bool);
namespace Navigation {
enum Action {Films,Inbox,Printer,Scan,Card,Settings,Classic,Storm,Repeat,AutoPlay,
 Display,Sound,Events,Language,Calibrate,Update,Guide,Credits,Tone,SpeakerLink,
 Report,Ticket,Warning,Drawing,Message,PrinterSetup,SaverSettings,Street,Portrait,Rain,Radio20,PhoneAlerts,AlertList,DeskClock,Network};
struct Item {Action action;const char *zh,*en;};
const Item mainList[]={
 {Films,"动画档案","Animations"},{AlertList,"通知","Alerts"},{Inbox,"收件箱","Inbox"},
 {Radio20,"近场通讯","Radio"},{Printer,"打印终端","Printer"},{Scan,"信号扫描","Signal scan"},
 {Card,"身份卡","ID card"},{Settings,"设置","Settings"}};
const Item options[]={
 {Display,"背光与绿调","Display"},{Sound,"声音与蓝牙","Sound & Bluetooth"},
 {PhoneAlerts,"手机通知","Phone alerts"},{SaverSettings,"屏保","Screen saver"},
 {Network,"网络与时间","Network & time"},
 {Calibrate,"触摸校准","Calibration"},{Update,"系统更新","System update"},
 {Guide,"操作说明","Instructions"},{Credits,"关于","About"},{Language,"语言","Language"}};
const Item savers[]={
 {Street,"维尔汀街景","Street"},{Portrait,"经典来电","Incoming call"},
 {Rain,"暴雨将至","The Storm"},{DeskClock,"桌面时钟","Desk clock"},
 {Events,"街景随机事件","Street events"}};
const Item archive[]={
 {Classic,"经典动画","Classic"},{Storm,"暴雨将至","The Storm"},
 {Repeat,"持续播放","Loop playback"},{AutoPlay,"开机播放","Play on startup"}};
const Item audio[]={{Tone,"提示音","Sound"},{SpeakerLink,"蓝牙音箱","BT speaker"}};
const Item printer[]={
 {Report,"通讯记录","Signal report"},{Ticket,"纪念凭条","Souvenir"},
 {Warning,"暴雨预警","Storm warning"},{Drawing,"涂鸦与画廊","Sketch & gallery"},
 {Message,"文本打印","Text print"},{PrinterSetup,"打印机设置","Printer setup"}};
struct List {
 const Item *items;int count;const char *zh,*en;int page;
 template<size_t N> List(const Item (&a)[N],const char *z,const char *e):
 items(a),count(N),zh(z),en(e),page(0){}
 int pages()const{return (count+3)/4;}
};
List root(mainList,"基金会联络器","Foundation"),prefs(options,"设置","Settings"),
 films(archive,"动画档案","Animations"),sound(audio,"声音与蓝牙","Sound & BT"),
 saverList(savers,"屏保","Screen saver"),print(printer,"打印终端","Printer");
List* current(){
 switch(screen){
 case MENU:return &root;
 case OPTIONS:return &prefs;
 case ARCHIVE:return &films;
 case SOUND_MENU:return &sound;
 case SAVER_MENU:return &saverList;
 case PRINT_D1:return D1::mode==D1::Menu?&print:nullptr;
 default:return nullptr;
 }
}
bool active(){return screen==HELP||current()!=nullptr;}
int helpPage=0;
int total(){return screen==HELP?2:current()->pages();}
int& page(){return screen==HELP?helpPage:current()->page;}
void turn(int delta){
 int target=page()+delta;
 if(target>=0&&target<total()){page()=target;nextDraw=0;}
}
const char *value(Action a){
 switch(a){
 case AlertList:return Notify::countTag();
 case PhoneAlerts:return !Notify::st?nullptr:Notify::st->channel?"LINK":Notify::st->known?"AUTO":nullptr;
 case Radio20:return Link20::unread?"NEW":Link20::on?"ON":nullptr;
 case Tone:return muted?"OFF":"ON";
 case Street:case Portrait:case Rain:case DeskClock:return saver==(a==DeskClock?ClockView:a-Street)?"*":nullptr;
 case Events:return surprises?"ON":"OFF";
 case Language:return englishUI?"EN":"ZH";
 case Repeat:return continuous?"ON":"OFF";
 case AutoPlay:return bootFilm?"ON":"OFF";
 case SpeakerLink:return Speaker::active()?"LINK":nullptr;
 case Storm:return !preferred?"*":nullptr;
 case Classic:return preferred?"*":nullptr;
 default:return nullptr;
 }
}
#include "menu_art.h"
static_assert(sizeof menuIcons==(PhoneAlerts+1)*128,"Update menu icons");
void bitmap(const uint8_t *src,int x,int y,int stride,int w,int h,int scale,int ink){
 for(int r=0;r<h;r++)for(int c=0;c<w;c++)
  if(src[stride*r+c/8]&(128>>(c%8)))rect(x+c*scale,y+r*scale,scale,scale,ink);
}
void lettering(int x,int y,const char* label,int ink=1){
 const uint8_t* ptr=(const uint8_t*)label;
 const auto end=menuCodes+sizeof(menuCodes)/sizeof(*menuCodes);
 while(*ptr){
  int lead=*ptr++;
  uint32_t cp=Shelf::utf(lead,[&](){return *ptr?int(*ptr++):-1;});
  auto pos=std::lower_bound(menuCodes,end,cp);
  int width=cp<128?6:12;
  if(pos!=end&&*pos==cp)bitmap(menuFont+24*(pos-menuCodes),x,y,2,width,12,2,ink);
  else Shelf::paint(x,y+4,cp,1,ink);
  x+=width*2;
 }
}
void heading(const List *list){
 rect(9,9,302,26);
 lettering(16,9,list?uiText(list->zh,list->en):uiText("操作说明","Controls"),0);
 char tag[10];snprintf(tag,sizeof tag,"%02d/%02d",page()+1,total());
 lettering(202,9,tag,0);
 for(int k=0;k<4;k++)rect(281+6*k,26-4*k,4,4+4*k,0);
}
void footer(){
 rect(10,205,300,2);
 if(total()>1)for(int i=0;i<2;i++){
  bool enabled=i?page()+1<total():page()>0;
  for(int j=0;j<9;j++)rect(56+i*104-j,219+(i?8-j:j),2*j+1,1,enabled?1:4);
 }
 rect(224,210,88,28);
 lettering(256,211,uiText("返回","Back"),0);
 rect(234,223,15,2,0);rect(247,217,2,7,0);
 for(int i=0;i<6;i++)rect(233+i,223-i,2,2,0),rect(233+i,223+i,2,2,0);
}
void draw(){
 memset(pixels,0,sizeof pixels);
 List *list=current();
 heading(list);
 static const char* help[][2]={
 {"待机   轻点或上滑打开菜单","Idle: tap or swipe up"},
 {"菜单   上下滑动或点箭头翻页","Menus: swipe up/down or tap arrows"},
 {"播放   下滑或长按退出","Playback: swipe down or hold to exit"},
 {"播放   左右滑动切换动画","Swipe left/right to switch films"},
 {"单击   进入或退出拍照模式","Tap to toggle photo mode"},
 {"双击   从头播放","Double tap to replay"},
 {"星号   上次选择的开机动画","* marks the last selected film"},
 {"阅读   左右滑动翻页","Reader: swipe left/right to turn"}};
 for(int row=0;row<4;row++){
  int i=4*page()+row,y=36+42*row;
  if(!list){Shelf::text(12,y+12,help[i][englishUI]);continue;}
  if(i>=list->count)break;
  const Item &item=list->items[i];
  if(item.action==AlertList)Notify::envelope(22,y+11);
  else if(item.action==Network)Desk::icon(0,19,y+4,2,1);
  else if(item.action==DeskClock)Desk::icon(3,19,y+4,2,1);
  else bitmap(menuIcons+128*item.action,19,y+4,4,32,32,1,1);
  lettering(62,y+8,uiText(item.zh,item.en));
  const char *v=value(item.action);
  if(v)lettering(299-strlen(v)*12,y+8,v);
  else for(int j=0;j<6;j++)rect(288+j,y+14+j,2,2),rect(288+j,y+24-j,2,2);
  if(row<3&&i+1<list->count)rect(12,y+40,296,1);
 }
 footer();
}
void toggle(bool &flag,const char* key){flag=!flag;settings.putBool(key,flag);}
void tap(int x,int y){
 if(y>=205){if(x<208)turn(x<104?-1:1);return;}
 List *list=current();
 if(!list||y<36||y>=204)return;
 int i=page()*4+(y-36)/42;
 if(i>=list->count)return;
 nextDraw=0;
 Action a=list->items[i].action;
 if(NetTime::running&&(a==Radio20||a==PhoneAlerts||a==Printer||a==SpeakerLink||a==Update)){NetTime::cancel=true;return;}
 switch(a){
 case Network:Link20::stop();enter(NET_MENU);break;
 case Films:enter(ARCHIVE);break;
 case Inbox:Shelf::launch();break;
 case AlertList:Notify::openList();break;
 case PhoneAlerts:Notify::returnTo=OPTIONS;Link20::stop();enter(NOTIFY);break;
 case Radio20:if(!LinkSwitch::request(LinkSwitch::Radio))Link20::open();break;
 case Printer:if(LinkSwitch::request(LinkSwitch::Printer))break;Link20::stop();D1::open();break;
 case Scan:baseline();enter(SCAN);break;
 case Card:enter(IDCARD);break;
 case Settings:enter(OPTIONS);break;
 case Classic:case Storm:playFilm(a==Classic);break;
 case Repeat:toggle(continuous,"repeatFilm");break;
 case AutoPlay:toggle(bootFilm,"bootFilm");break;
 case Display:enter(LCD_MENU);break;
 case Sound:enter(SOUND_MENU);break;
 case SaverSettings:enter(SAVER_MENU);break;
 case Street:case Portrait:case Rain:case DeskClock:{
  uint8_t choice=a==DeskClock?ClockView:a-Street;
  if(saver!=choice){
   if(settings.putUChar("saver",choice)!=1){Serial.println("Saver save failed");break;}
   saver=choice;
  }
  idleStart();
  break;
 }
 case Events:toggle(surprises,"events");break;
 case Language:toggle(englishUI,"uiEn");break;
 case Calibrate:startCal();break;
 case Update:rescueError=false;enter(SYSTEM_UPDATE);break;
 case Guide:enter(HELP);break;
 case Credits:enter(ABOUT);break;
 case Tone:toggle(muted,"mute");cue(4096);break;
 case SpeakerLink:if(LinkSwitch::request(LinkSwitch::Audio))break;Link20::stop();enter(BT_MENU);break;
 case Report:D1::chooseEntry(0);break;
 case Ticket:D1::chooseEntry(1);break;
 case Warning:D1::chooseEntry(2);break;
 case Drawing:D1::chooseEntry(3);break;
 case Message:D1::chooseEntry(4);break;
 case PrinterSetup:D1::chooseEntry(5);break;
 }
}
void hint(bool film){
 bool &show=film?showFilmTip:showIdleTip;
 if(!show)return;
 if(millis()-(film?epoch:uiTime)>2400){
  settings.putBool(film?"filmHint":"idleHint",true);show=false;return;
 }
 if(film&&photoMode)return;
 rect(16,210,288,24);
 Shelf::text(24,214,film?uiText("轻点拍照  双击重播  下滑退出","Tap: photo  2x: replay  Down: exit"):
 uiText("轻点或上滑打开菜单","Tap or swipe up"),304,0);
}
// Hand-plotted half emblem, mirrored around the bow knot.
void splash(){
 memset(pixels,0,sizeof pixels);
 for(int side:{-1,1}){
  auto line=[side](int a,int b,int y,int ink){
   rect(159+(side<0?-2*b:2*a),22+2*y,2*(b-a+1),2,ink);
  };
  for(int y=0;y<=60;y++){
   for(int x=0;x<=29;x++){
    int r=x*x+(y-30)*(y-30);
    if(r>=477&&r<=859)line(x,x,y,r<535||r>790?1:3);
   }
   if(y>=25&&y<=59){
    int w=1+(y-25)/6+max(0,y-51)/3;
    line(0,w,y,1);if(w>1)line(1,w-1,y,3);
    if(y<49)line(0,0,y,7);
   }
  }
  for(int y=4;y<=36;y++){
   int a=y<24?(24-y)*(24-y)/28:(y-24)*4/3;
   int b=y<13?33-(y-4)/3:y<25?33-abs(y-18)/2:26-(y-25);
   if(a>b)continue;
   line(a,b,y,1);
   if(b>a+2)line(a+1,b-1,y,3);
   for(int x=a+1;x<b;x++){
    int top=25-x*4/5+x*x/145,fold=25-x*3/5+x*x/90;
    if(y==top||y==fold+1||y==25+x/7)line(x,x,y,1);
    if(y==fold||y==24+x/8)line(x,x,y,7);
   }
  }
 }
 rect(153,68,14,10);rect(155,70,10,4,4);
 Shelf::text(76,154,"ST. PAVLOV FOUNDATION");
 Shelf::text(140,177,"SPF-I");
 for(int i=0;i<12;i++)rect(89+i*12,206,10,4,i*120<=millis()-uiTime?1:4);
}
}
