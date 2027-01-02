// SPDX-License-Identifier: GPL-3.0-only
// Included in Notify. The LCD compositor clips rect() even above the viewport.
constexpr uint32_t duration=5300;
static uint32_t shownAt;
static Screen returnTo=OPTIONS;
bool surface(){return screen==IDLE||screen==MENU;}
bool visible(){return st&&st->popup&&st->n&&surface()&&millis()-shownAt<duration;}
int top(uint32_t age){
 int t=age<320?320-age:age>duration-240?(age-(duration-240))*320/240:0;
 return 7-int(94u*t*t*t/(320u*320*320));
}
static int page;
static bool detail,forgetAsk;
static Screen listOrigin=MENU;
void envelope(int x,int y){
 rect(x,y,26,18);rect(x+2,y+2,22,14,0);
 for(int i=0;i<6;i++){
  rect(x+2*i+1,y+2+i,2,2);rect(x+23-2*i,y+2+i,2,2);
  if(i<4){rect(x+2*i+1,y+15-i,2,1);rect(x+23-2*i,y+15-i,2,1);}
 }
}
void box(int x,int y,int w,int h,int c){
 rect(x+2,y,w-4,h,c);rect(x+1,y+1,w-2,h-2,c);rect(x,y+2,w,h-4,c);
}
struct Parts {String sender,body;};
Parts parts(const Card& c){
 if(c.app){
  const auto &name=AppNames::names[c.app];
  String head=uiText(name.zh,name.en),title=c.title,body=c.body;
  title.trim();body.trim();
  if(title.length()&&title!=name.zh&&!title.equalsIgnoreCase(name.en)){
   head+="  ";head+=title;
  }
  if(!body.length()||body=="New notification")body=uiText("收到一条新消息","New message");
  return {head,body};
 }
 String s=c.body;
 int pos=s.indexOf(" / ");int skip=3;
 if(pos<0){pos=s.indexOf(" · ");skip=4;}
 if(pos<0){pos=s.indexOf("  ·  ");skip=6;}
 if(pos<0)return {String(st->ios?"iPhone":"Android"),s};
 String label=s.substring(0,pos),body=s.substring(pos+skip);
 if(!st->ios){
  auto id=AppNames::find((const unsigned char*)label.c_str(),label.length(),false);
  if(id)label=uiText(AppNames::names[id].zh,AppNames::names[id].en);
 }
 if(body=="New notification"||body=="新通知")body=uiText("新通知","New notification");
 return {label,body};
}
String when(const Card& c){
 if(c.stamp[0])return String(c.stamp);
 uint32_t minutes=(millis()-c.at)/60000;
 if(!minutes)return String(uiText("刚刚","now"));
 return minutes<60?String(minutes)+"m":String(minutes/60)+"h";
}
void prepare(Card &c){
 c.at=millis();c.fresh=true;c.stamp[0]=0;
 if(!st->ios&&strlen(c.body)>8&&c.body[0]=='['&&c.body[3]==':'&&c.body[6]==']'&&c.body[7]==' '){
  memcpy(c.stamp,c.body+1,5);c.stamp[5]=0;
  memmove(c.body,c.body+8,strlen(c.body+8)+1);
 }
 if(!st->ios&&!st->details){
  String head=parts(c).sender;
  if(head.length()>64)head="Android";
  String brief=head+" / "+uiText("新通知","New notification");
  strlcpy(c.body,brief.c_str(),sizeof c.body);
 }
}
void banner(){
 if(!visible())return;
 int y=top(millis()-shownAt);
 box(12,y+2,300,76,3);box(10,y,300,76,1);box(11,y+1,298,74,0);
 envelope(20,y+6);
 auto p=parts(st->inbox[0]);
 Shelf::text(55,y+7,p.sender,244);Shelf::text(256,y+7,when(st->inbox[0]),304,2);
 rect(20,y+28,280,1,2);
 auto s=(const uint8_t*)p.body.c_str();int x=20,row=0;
 while(*s){
  int lead=*s++;auto cp=Shelf::utf(lead,[&](){return *s?int(*s++):-1;});
  int w=Shelf::width(cp);
  if(x+w>300){x=20;row++;}
  if(row>1||(row==1&&x+w>286&&*s)){for(int i=0;i<3;i++)rect(287+i*4,y+66,2,2);break;}
  Shelf::paint(x,y+34+row*18,cp);x+=w;
 }
}
void show(int index){
 detail=true;st->index=index;st->inbox[index].fresh=false;page=index/3;nextDraw=0;
}
bool touch(Point a,int dx,int dy){
 uint32_t age=millis()-shownAt;
 if(!visible()||a.y>top(age)+82)return false;
 st->popup=false;nextDraw=0;
 if(abs(dx)<30&&abs(dy)<24){
  listOrigin=screen;show(0);enter(ALERTS);
 }
 return true;
}
