#include <SD.h>
#include <mbedtls/sha256.h>
#include <new>
#include "card_font.h"
namespace Shelf {
extern const uint8_t data[] asm("_binary_reader_bin_start");
extern const uint8_t dataEnd[] asm("_binary_reader_bin_end");
const uint16_t *gb=(const uint16_t*)data,*codes=gb+8178;
constexpr int N=7544;
const uint8_t* glyph(uint32_t c){
 auto it=c>0xffff?codes+N:std::lower_bound(codes,codes+N,c);
 if(it==codes+N||*it!=c){if(auto ext=CardFont::lookup(c))return ext;}
 if(it==codes+N||*it!=c)it=std::lower_bound(codes,codes+N,0x25a1);
 return (const uint8_t*)(codes+N)+32*(it-codes);
}
int width(uint32_t c){return c<128?8:16;}
void paint(int x,int y,uint32_t c,int scale=1,int ink=1){
 if(c<=32||c==0x3000)return;
 const auto b=glyph(c);
 for(int j=0;j<16;j++)for(int i=0;i<width(c);i++)
  if(b[j*2+i/8]&(128>>(i%8)))rect(x+i*scale,y+j*scale,scale,scale,ink);
}
template<class F> uint32_t utf(int c,F get,uint32_t invalid=0x25a1){
 if(c<128)return c;
 int n=c<194?0:c<224?1:c<240?2:c<245?3:0;
 if(!n)return invalid;
 uint32_t minimum=n==1?128:n==2?2048:65536;
 uint32_t v=c&(127>>(n+1));
 while(n--){int b=get();if((b&192)!=128)return invalid;v=(v<<6)|(b&63);}
 return v<minimum||v>0x10ffff||(v>=0xd800&&v<=0xdfff)?invalid:v;
}
void text(int x,int y,String s,int end=314,int ink=1){
 const auto *p=(const uint8_t*)s.c_str();
 while(*p){
  int c=*p++;uint32_t u=utf(c,[&](){return *p?int(*p++):-1;});
  if(x+width(u)>end)return;
  paint(x,y,u,1,ink);x+=width(u);
 }
}
void title(String label,String tag){
 rect(6,5,308,26);text(13,10,label,205,0);text(303-tag.length()*8,10,tag,310,0);
}
void btn(int x,int y,int w,int h,String s){
 rect(x,y,w,h);rect(x+1,y+1,w-2,h-2,0);
 int len=0;for(int j=0;j<s.length();j++)if((s[j]&192)!=128)len+=uint8_t(s[j])<128?8:16;
 text(x+(w-len)/2,y+(h-16)/2,s);
}
enum State {ASK,CREATE,CONFIRM,LOGIN,LIST,READ,TOOLS,EMPTY,JUMP};
State state;
File file;
String files[96],input,first,msg,tag;
int count=0,listAt=0,book=0,enc=0,zoom=1,failures=0;
bool mounted=false,dirty=true,failed=false;
uint32_t usedAt,blockUntil=0,cursor=0,limit=0,base=0,bufStart=0,bufSize=0;
uint8_t buf[4096];
struct Mark{uint32_t pos=0,num=1,bookmark=0,markNum=0;};
Mark mark;
// Two alternating slots. Never truncate the last verified record.
struct Record {
 uint32_t magic=0x53504531,serial=0;
 Mark value;
 uint32_t size=0,scale=1,check=0;
};
static_assert(sizeof(Record)==36,"card record format");
uint32_t checksum(const Record &r){
 uint32_t h=2166136261u;
 const uint8_t* bytes=(const uint8_t*)&r;
 for(size_t j=0;j<sizeof(r)-4;j++)h=(h^bytes[j])*16777619u;
 return h;
}
// Keep both alternating records together on cards used before V15.
const char* recordDir="/SPF-I";
String slot(String key,int n){return String(recordDir)+"/"+key+String(n)+".dat";}
bool readRecord(String key,int n,Record& out){
 String path=slot(key,n);
 if(!SD.exists(path))return false;
 File f=SD.open(path,FILE_READ);
 if(!f||f.size()!=sizeof(Record)||f.read((uint8_t*)&out,sizeof(out))!=sizeof(out))return false;
 return out.magic==0x53504531&&out.serial&&out.check==checksum(out);
}
bool loadRecord(String key,Record& out){
 Record a,b;bool va=readRecord(key,0,a),vb=readRecord(key,1,b);
 if(!va&&!vb)return false;
 out=va&&(!vb||a.serial>b.serial)?a:b;return true;
}
uint32_t revision=0;
bool storeRecord(String key,Record record,uint32_t& rev){
 if(!SD.exists(recordDir)&&!SD.mkdir(recordDir))return false;
 record.serial=rev+1;record.check=checksum(record);
 int n=record.serial&1;
 File f=SD.open(slot(key,n),FILE_WRITE);
 if(!f||f.write((uint8_t*)&record,sizeof(record))!=sizeof(record))return false;
 f.flush();f.close();Record check;
 if(!readRecord(key,n,check)||check.check!=record.check)return false;
 rev=record.serial;return true;
}
uint32_t after=0;
void change(State next,String m=""){
 state=next;msg=m;dirty=true;nextDraw=0;usedAt=millis();
}
void close(){
 file.close();CardFont::stop();if(mounted){SD.end();mounted=false;}
 input="";first="";count=0;
}
void (*onExit)()=nullptr;
void exitToMenu(){
 close();
 auto resume=onExit;onExit=nullptr;
 if(resume)resume();else enter(MENU);
}
void begin(){
 close();enter(INBOX);
 change(!settings.isKey("pin10")?ASK:settings.getBytesLength("pin10")==48?LOGIN:LIST);
}
void listDir(const char* dir){
 File folder=SD.open(dir);
 if(!folder||!folder.isDirectory())return;
 while(count<96){
  File f=folder.openNextFile();if(!f)break;
  String path=f.path(),name=f.name();name.toLowerCase();
  if(!f.isDirectory()&&!name.startsWith(".")&&name.endsWith(".txt"))files[count++]=path;
  f.close();
 }
 folder.close();
}
void mount(){
 close();listAt=0;
 mounted=SD.begin(5,SPI,8000000,"/sd",4,false);
 if(!mounted){change(EMPTY,uiText("未检测到存储卡","No card detected"));return;}
 recordDir=SD.exists("/SPE-I")?"/SPE-I":"/SPF-I";
 listDir("/");
 if(SD.exists("/Books"))listDir("/Books");
 if(!count){change(EMPTY,uiText("未找到 TXT 文件","No TXT files found"));return;}
 CardFont::start();
 std::sort(files,files+count);
 Record last;
 uint32_t recent=loadRecord("recent",last)?last.value.pos:settings.getUInt("recent10",0);
 for(int j=0;j<count;j++){
  uint32_t h=2166136261u;for(char c:files[j])h=(h^uint8_t(c))*16777619u;
  if(h==uint32_t(recent)){std::swap(files[0],files[j]);break;}
 }
 change(LIST);
}
int take(){
 if(cursor>=limit)return -1;
 if(cursor<bufStart||cursor>=bufStart+bufSize){
  if(!file.seek(cursor)){failed=true;return -1;}
  bufStart=cursor;bufSize=file.read(buf,min((uint32_t)sizeof buf,limit-cursor));
  if(!bufSize||bufSize>sizeof buf){failed=true;return -1;}
 }
 return buf[cursor++-bufStart];
}
int code(){
 int a=take();if(a<0)return -1;
 if(enc>=2){
  int b=take();if(b<0)return -1;
  int hi=enc==2?a+256*b:b+256*a;
  if(hi<0xd800||hi>0xdfff)return hi;
  if(hi>=0xdc00)return 0x25a1;
  uint32_t saved=cursor;int x=take(),y=take();
  int lo=enc==2?x+256*y:y+256*x;
  if(x<0||y<0||lo<0xdc00||lo>0xdfff){cursor=saved;return 0x25a1;}
  return 0x10000+((hi-0xd800)<<10)+(lo-0xdc00);
 }
 if(enc==1&&a>=128){
  int b=take();return a>=161&&a<=247&&b>=161&&b<=254?gb[(a-161)*94+b-161]:0x25a1;
 }
 return utf(a,take);
}
uint32_t layout(uint32_t offset,bool draw){
 cursor=offset;int x=8,y=6;
 int rows=zoom==1?10:5;
 for(int row=0;row<rows&&cursor<limit&&!failed;){
  uint32_t before=cursor;int c=code();if(c<0)break;
  if(c==13){uint32_t saved=cursor;if(code()!=10)cursor=saved;c=10;}
  if(c==10){x=8;y+=20*zoom;row++;continue;}
  if(c==9)c=0x3000;
  if(c<32)continue;
  int w=width(c)*zoom;
  if(x+w>312){
   row++;x=8;y+=20*zoom;
   if(row==rows){cursor=before;break;}
  }
  if(draw)paint(x,y,c,zoom);
  x+=w;
 }
 return cursor;
}
uint32_t pageMap[2048];
uint32_t indexed=0,indexPos=0,total=0,wanted=0;
void resetIndex(){indexed=total=wanted=0;indexPos=base;pageMap[0]=base;}
void save(){
 Record r;r.value=mark;r.size=limit;r.scale=zoom;
 if(!storeRecord(tag,r,revision))msg=uiText("卡写入失败","Write error");
}
void indexTick(){
 if(state==EMPTY||!file||total||failed||(state!=READ&&state!=JUMP&&state!=TOOLS))return;
 uint32_t start=micros();
 do{
  if(indexed%32==0&&indexed<65536)pageMap[indexed/32]=indexPos;
  auto end=layout(indexPos,false);
  if(mark.pos>=indexPos&&mark.pos<end){mark.num=indexed+1;mark.pos=indexPos;dirty=true;}
  if(mark.markNum&&mark.bookmark>=indexPos&&mark.bookmark<end){mark.markNum=indexed+1;mark.bookmark=indexPos;}
  if(end<=indexPos||failed){failed=true;break;}
  indexPos=end;++indexed;
  if(indexPos>=limit){total=indexed;dirty=true;break;}
 }while(micros()-start<3500);
}
void go(uint32_t n){
 if(total)n=min(total,n);
 if(!n)n=1;
 if(n>indexed+1){wanted=n;msg=uiText("正在定位","Locating...");dirty=true;return;}
 uint32_t block=min((n-1)/32,2047u);
 if(block*32>=indexed&&block)block--;
 uint32_t pos=pageMap[block];
 for(uint32_t j=block*32+1;j<n&&!failed;j++)pos=layout(pos,false);
 if(failed)return;
 wanted=0;mark.num=n;mark.pos=pos;change(READ);save();
}
void tick(){
 if(millis()-usedAt>=180000){exitToMenu();return;}
 indexTick();
 if(wanted&&(total||indexed>=wanted))go(wanted);
 if(failed){failed=false;file.close();change(EMPTY,uiText("读取失败，请检查存储卡","Read failed. Check the card."));}
}
void openBook(int i){
 book=i;file.close();file=SD.open(files[i],FILE_READ);
 if(!file||!file.size()){file.close();change(LIST,uiText("文件为空或不可读","Empty or unreadable file"));return;}
 limit=file.size();bufSize=cursor=0;failed=false;
 int a=take(),b=take(),c=take();
 base=0;enc=0;
 if(a==239&&b==187&&c==191)base=3;
 else if(a==255&&b==254){base=2;enc=2;}
 else if(a==254&&b==255){base=2;enc=3;}
 else{
  cursor=0;
  while(cursor<min(4096u,limit)){
   int ch=take();if(ch<0)break;
   if(ch>=128&&utf(ch,take,0xffffffffu)==0xffffffffu){enc=1;break;}
  }
 }
 if(failed||limit<=base){failed=false;file.close();change(LIST,uiText("无可读内容","No readable text"));return;}
 uint32_t h=2166136261u;for(char ch:files[i])h=(h^uint8_t(ch))*16777619u;
 Record recent;
 if(!loadRecord("recent",recent)||recent.value.pos!=h){
  recent.value.pos=h;uint32_t rev=recent.serial;storeRecord("recent",recent,rev);
 }
 h^=limit;
 for(int j=0;j<min(96u,bufSize);j++)h=(h^buf[j])*16777619u;
 tag="b"+String(h,HEX);zoom=settings.getBool("large10",false)?2:1;
 mark=Mark();mark.pos=base;
 Record saved;revision=0;
 bool found=loadRecord(tag,saved);
 if(found){
  revision=saved.serial;
  if(saved.size==limit){mark=saved.value;zoom=saved.scale==2?2:1;}
 }else if(settings.isKey(tag.c_str())&&settings.getBytesLength(tag.c_str())==sizeof mark)
  settings.getBytes(tag.c_str(),&mark,sizeof mark);
 if(!mark.num||mark.num>limit||mark.pos>=limit||mark.pos<base){mark=Mark();mark.pos=base;}
 if(mark.bookmark>=limit||mark.bookmark<base||mark.markNum>limit)mark.markNum=0;
 if(mark.pos>=limit||mark.pos<base)mark.pos=base;
 resetIndex();change(READ);
 if(!found)save();
}
void draw(){
 if(!dirty)return;
 dirty=false;memset(pixels,0,sizeof pixels);
 if(state==READ){
  after=layout(mark.pos,true);
  int bar=limit?int(304ull*after/limit):0;
  rect(8,206,304,1,4);rect(8,205,bar,3);
  text(9,215,msg.length()?msg:mark.markNum&&mark.bookmark==mark.pos?uiText("已标记","Marked"):uiText("选项","Options"),105);
  text(106,215,String(mark.num)+"/"+(total?String(total):"..."),222);
  return;
 }
 title(uiText("收件箱","Inbox"),state==LIST?String(listAt/5+1)+" / "+String((count+4)/5):state==JUMP?"PAGE":state==TOOLS?"TXT":state==EMPTY?"TF":"PIN");
 if(state==ASK){
  text(20,58,msg.length()?msg:uiText("访问设置","Access control"));text(20,92,uiText("可设置四位数字访问码。","Set an optional four-digit PIN."));
  text(20,118,uiText("仅限本机，文件保持原样。","Local lock only. Files stay as is."));
  btn(10,151,145,48,uiText("跳过","Skip"));btn(164,151,146,48,uiText("设置","Set PIN"));
 }else if(state==EMPTY){
  text(16,69,msg);text(16,106,uiText("位置  /  或  /Books","Look in / or /Books"));
  btn(10,151,300,48,uiText("重新读取","Reload"));
 }else if(state==LIST){
  for(int i=listAt;i<min(count,listAt+5);i++){
   int y=40+(i-listAt)*33;
   String name=files[i].substring(files[i].lastIndexOf('/')+1);
   text(10,y,String(i+1));text(43,y,name.substring(0,name.length()-4),308);rect(9,y+24,300,1,3);
  }
  if(msg.length())text(12,215,msg,219);
  else {text(10,215,uiText("上一页","Prev"));text(84,215,uiText("访问码","PIN"));text(157,215,uiText("下一页","Next"));}
 }else if(state==TOOLS){
  text(10,40,files[book]);
  String actions[]={uiText("返回正文","Resume"),uiText("返回目录","Files"),uiText("添加书签","Bookmark"),mark.markNum?String(uiText("书签 ","Page "))+mark.markNum:uiText("暂无书签","No bookmark"),uiText("跳转页码","Go to page"),zoom==1?uiText("放大字号","Large text"):uiText("标准字号","Normal text")};
  for(int k=0;k<6;k++)btn(9+(k%2)*154,67+(k/2)*47,146,43,actions[k]);
  text(12,216,msg.length()?msg:String(uiText("第 ","Page "))+mark.num+uiText(" 页 ","  ")+(enc==0?"UTF-8":enc==1?"GB2312":"UTF-16"),222);
 }else{
  text(14,41,msg.length()?msg:state==JUMP?uiText("输入页码","Page number"):state==LOGIN?uiText("输入访问码","Enter PIN"):state==CREATE?uiText("设置访问码","Set PIN"):uiText("再次输入","Repeat PIN"));
  String dots;for(int j=0;j<input.length();j++)dots+="* ";
  text(205,41,state==JUMP?input:dots);
  for(int i=0;i<12;i++)btn(9+(i%3)*102,65+i/3*35,97,32,i==9?uiText("删除","Delete"):i==10?"0":i==11?uiText("确认","OK"):String(i+1));
 }
}
void pin(){
 if(state==CREATE){first=input;input="";change(CONFIRM);return;}
 if(state==CONFIRM&&input!=first){first=input="";change(CREATE,uiText("不一致，重新设置","Mismatch. Try again."));return;}
 uint8_t token[48]={},hash[32]={},material[20]={};
 if(state==LOGIN){
  if(settings.getBytes("pin10",token,48)!=48){exitToMenu();return;}
 }else esp_fill_random(token,16);
 memcpy(material,token,16);memcpy(material+16,input.c_str(),4);
 mbedtls_sha256_ret(material,20,hash,0);
 first=input="";
 if(state==LOGIN&&memcmp(hash,token+16,32)){
  if(++failures>=5){blockUntil=millis()+30000;failures=0;change(LOGIN,uiText("请稍后再试","Try again later"));}
  else change(LOGIN,uiText("访问码错误","Wrong PIN"));
  return;
 }
 if(state==CONFIRM){
  memcpy(token+16,hash,32);
  if(settings.putBytes("pin10",token,48)!=48){change(ASK,uiText("保存失败","Save failed"));return;}
 }
 failures=0;mount();
}
void turn(bool forward){
 if(wanted)return;
 if(forward&&after<limit&&after>mark.pos){mark.pos=after;mark.num++;change(READ);save();}
 else if(!forward&&mark.num>1)go(mark.num-1);
}
void click(int x,int y){
 usedAt=millis();dirty=true;nextDraw=0;
 if(state==ASK&&y>=150&&y<201){
  if(x<160){uint8_t off=0;if(settings.putBytes("pin10",&off,1)==1)mount();else change(ASK,uiText("保存失败","Save failed"));}
  else change(CREATE);
 }else if(state==EMPTY&&y>=150&&y<201){
  mount();
 }else if(state==LIST){
  if(y>=201){
   if(y<205||x>=220)return;
   if(msg.length()){msg="";return;}
   if(x<72)listAt=max(0,listAt-5);
   else if(x>=145){if(listAt+5<count)listAt+=5;}
   else {input="";change(ASK);}
   msg="";
  }else if(y>=34){
   int i=listAt+(y-34)/33;if(i<count&&i<listAt+5)openBook(i);
  }
 }else if(state==READ){
  if(y>=205||(x>=104&&x<216)){wanted=0;change(TOOLS);}
  else turn(x>=216);
 }else if(state==TOOLS&&y>=64&&y<207){
  int k=2*((y-64)/47)+(x>=160);
  if(k==0)change(READ);
  if(k==1){file.close();change(LIST);}
  if(k==2){mark.bookmark=mark.pos;mark.markNum=mark.num;msg=uiText("书签已保存","Bookmark saved");save();}
  if(k==3&&mark.markNum){mark.pos=mark.bookmark;mark.num=mark.markNum;change(READ);save();}
  if(k==4){input="";change(JUMP);}
  if(k==5){zoom=3-zoom;resetIndex();change(READ);save();}
 }else if((state==LOGIN||state==CREATE||state==CONFIRM||state==JUMP)&&y>=64&&x>=5&&x<315){
  if(state==LOGIN&&blockUntil&&int32_t(blockUntil-millis())>0){msg=uiText("请稍后再试","Try again later");return;}
  int k=(y-64)/35*3+(x-5)/103;
  if(y>=204||k>=12)return;
  msg="";
  if(k==9){if(input.length())input.remove(input.length()-1);}
  else if(k==11){
   if(state==JUMP){int n=input.toInt();if(n>0){change(READ);go(n);}}
   else if(input.length()==4)pin();
   else msg=uiText("请输入四位数字","Enter four digits");
  }else if(input.length()<(state==JUMP?6:4))input+=String((k+1)%11);
 }
}
void back(){
 usedAt=millis();wanted=0;
 if(state==READ){file.close();change(LIST);}
 else if(state==JUMP){input="";change(TOOLS);}
 else if(state==TOOLS)change(READ);
 else if(state==CONFIRM){first=input="";change(CREATE);}
 else if(state==CREATE){first=input="";change(ASK);}
 else if(state==ASK&&mounted)change(LIST);
 else exitToMenu();
}
void launch(void (*resume)()=nullptr){onExit=resume;begin();if(state==LIST)mount();}
void testLayout(){
 // RAM-only regression test before display power-up. Never accesses user files.
 for(int i=0;i<200;i++)memcpy(buf+3*i,"中",3);
 bufStart=0;bufSize=limit=600;enc=0;zoom=1;
 bool ok=(uintptr_t(dataEnd)-uintptr_t(data)==272852)&&layout(0,true)==570&&layout(570,false)==600;
 zoom=2;ok=ok&&layout(0,false)==135;zoom=1;
 buf[0]=0xd6;buf[1]=0xd0;enc=1;cursor=0;
 ok=ok&&code()==0x4e2d;
 enc=0;cursor=0;limit=bufSize=0;
 state=CREATE;click(50,80);click(149,185);click(240,150);click(145,80);click(240,185);
 ok=ok&&state==CONFIRM&&first=="1092";
 back();ok=ok&&state==CREATE&&!first.length();back();ok=ok&&state==ASK;
 state=JUMP;back();ok=ok&&state==TOOLS;back();ok=ok&&state==READ;
 first=input="";state=ASK;
 Serial.printf("TXT layout/GB/PIN test: %s\n",ok?"OK":"FAIL");
}
}
