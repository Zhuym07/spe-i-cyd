// SPF-I — Zhuym07 / CkarFly. GPL-3.0-only, see TERMS.md.
// SPF-I print terminal 2026-12-31. GPL-3.0-only. See TERMS.md.
#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include <esp_spp_api.h>
#include <sys/time.h>
#include <SPIFFS.h>
#include <esp_partition.h>
namespace D1 {
#include "art.h"
#include "tiles.h"
void sheet(int index){
 const uint8_t* buf=tiles[index];
 for(int i=0;i<38400;i++){int q=buf[i/4]>>(6-2*(i%4));pixels[i]=((q>>1)&1)|((q&1)<<4);}
 if(englishUI)EnglishUI::tools(index);
}
enum Mode {Menu,Choose,Config,Phone,Preview,Running,Result,Found,Sign,Proof,Wipe,Discard,SizePanel,PadHome,GalleryGrid,ReplaceArt};
Mode mode=Menu;
// One ticket only. No filesystem, serial or radio export of pen input.
using PenRow=uint8_t[38];
PenRow* ink=nullptr;
PenRow* tail[3]={};
bool sketch=false;
int scrollY=0,extent=0;
PenRow& rowAt(int y){return y<160?ink[y]:tail[y/160-1][y%160];}
bool hasInk=false;
int px=-1,py=-1;
// Per-stroke XOR masks. Keep sparse strokes compact and cap memory at two viewports.
constexpr int viewBytes=160*sizeof(PenRow);
uint8_t *delta=nullptr,*history=nullptr;
struct UndoEntry{int y,bytes;};
UndoEntry undoStack[12];
int usedHistory=0,undoCount=0;
bool eraser=false,variablePen=true;
#include "paintbar.h"
void resetUndo(){
 usedHistory=undoCount=0;eraser=false;
 if(delta)memset(delta,0,viewBytes);
 if(history)memset(history,0,viewBytes);
}
void releaseUndo(){
 resetUndo();free(delta);free(history);delta=history=nullptr;
}
bool prepareUndo(){
 if(!delta)delta=(uint8_t*)calloc(viewBytes,1);
 if(!history)history=(uint8_t*)calloc(viewBytes,1);
 if(!history||!delta){releaseUndo();return false;}
 return true;
}
void trimInk(){
 while(extent>0){
  auto &r=rowAt(extent-1);int i=0;while(i<38&&!r[i])i++;
  if(i<38)break;
  extent--;
 }
 hasInk=extent>0;
}
void finishStroke(){
 px=py=-1;
 if(eraser||tone)trimInk();
 if(!delta)return;
 int n=0;
 for(int i=0;i<viewBytes;i++)if(delta[i])n+=3;
 if(!n)return;
 n=min(n,viewBytes);
 while(undoCount>=12||usedHistory+n>viewBytes){
  int drop=undoStack[0].bytes;usedHistory-=drop;
  memmove(history,history+drop,usedHistory);
  --undoCount;memmove(undoStack,undoStack+1,undoCount*sizeof(UndoEntry));
 }
 undoStack[undoCount++]={scrollY,n};
 uint8_t *dst=history+usedHistory;
 if(n==viewBytes)memcpy(dst,delta,n);
 else for(int i=0;i<viewBytes;i++)if(delta[i]){*dst++=i&255;*dst++=i>>8;*dst++=delta[i];}
 usedHistory+=n;memset(delta,0,viewBytes);
}
void undoStroke(){
 if(!undoCount)return;
 auto e=undoStack[--undoCount];scrollY=e.y;usedHistory-=e.bytes;
 uint8_t *p=history+usedHistory;
 for(int j=0;j<e.bytes;){
  int i=j;
  if(e.bytes!=viewBytes){i=p[j]+256*p[j+1];j+=2;}
  rowAt(scrollY+i/38)[i%38]^=p[j++];
 }
 memset(p,0,e.bytes);extent=max(extent,scrollY+160);trimInk();px=py=-1;
}
// XPT2046 z1 + 4095 - z2 is a contact proxy, not calibrated force.
int lastRadius=1;
int penRadius(int z,bool first){
 if(eraser)return rubberR;
 static int smooth=0,level=0;
 if(!variablePen)return brushR;
 constexpr int limits[]={1100,2050,2850};
 smooth=first?z:(smooth*3+z*2+2)/5;
 if(first)level=0;
 while(level<3&&smooth>=limits[level]+(first?0:85))level++;
 while(level>0&&smooth<limits[level-1]-85)level--;
 return scaledRadius(brushR,level);
}
void eraseInk(){resetUndo();if(ink)memset(ink,0,160*sizeof(PenRow));for(auto p:tail)if(p)memset(p,0,160*sizeof(PenRow));extent=scrollY=0;px=py=-1;hasInk=false;}
void leavePad(){eraseInk();releaseUndo();for(auto &p:tail){free(p);p=nullptr;}sketch=false;tone=0;}
bool prepareInk(){if(!ink)ink=(PenRow*)calloc(160,sizeof(PenRow));return ink!=nullptr;}
bool newPad(){
 leavePad();if(!prepareInk())return false;
 for(auto &p:tail)if(!(p=(PenRow*)calloc(160,sizeof(PenRow)))){leavePad();return false;}
 if(!prepareUndo()){leavePad();return false;}
 sketch=true;mode=Sign;return true;
}
bool signing(){return screen==PRINT_D1&&mode==Sign;}
void stroke(int x,int y,int radius){
 x-=8;y-=26;
 if(unsigned(x)>=304||unsigned(y)>=160){px=py=-1;return;}
 if(px<0||abs(px-x)>96||abs(py-y)>80){px=x;py=y;lastRadius=radius;}
 int n=max(1,max(abs(x-px),abs(y-py)));
 for(int k=0;k<=n;k++){
  int a=px+(x-px)*k/n,b=py+(y-py)*k/n;
  int r=(lastRadius*(n-k)+radius*k+n/2)/n;
  for(int j=max(0,b-r);j<=min(159,b+r);j++)
   for(int i=max(0,a-r);i<=min(303,a+r);i++)
    if((i-a)*(i-a)+(j-b)*(j-b)<=r*r+r){
     uint8_t &v=rowAt(j+scrollY)[i/8],mask=128>>(i%8);
     bool black=!eraser&&halftone(tone,i,j+scrollY);
     if(bool(v&mask)!=black){
      v^=mask;if(delta)delta[38*j+i/8]^=mask;
      if(black){extent=max(extent,j+scrollY+1);hasInk=true;}
     }
    }
 }
 px=x;py=y;lastRadius=radius;
}
bool markAt(int x,int y){return rowAt(y+scrollY)[x/8]&(128>>(x%8));}
// Filter only LCD luminance. The printer and history keep the raw one-bit dots.
int lcdInk(int x,int y){
 int sum=0;
 for(int j=max(0,y-1);j<=min(159,y+1);j++)
  for(int i=max(0,x-1);i<=min(303,x+1);i++)
   if(markAt(i,j))sum+=(i==x?2:1)*(j==y?2:1);
 return sum==0?0:sum<3?7:sum<6?4:sum<10?5:sum<14?6:1;
}
bool pageDot(int x,int y){return rowAt(y)[x/8]&(128>>(x%8));}
int sketchRows(){return (extent*352+303)/304;}
enum Stage {Idle,Radio,Inquiry,Link,Settle,Hello,Model,Feed,Lines,Tear,Finish};
Stage stage=Idle;
uint8_t addr[6]={},devices[12][6];
char devNames[12][38]={},peer[38]={},reported[38]={};
int profile=0,lookup=0;
volatile bool modelReady=false;
bool wide=false,legacy=false;
void copyName(char *to,const uint8_t*from,int n){
 int i=0;for(;i<min(n,37)&&from[i]>=32;i++)to[i]=from[i];to[i]=0;
}
int detect(String s){
 s.toUpperCase();s.trim();s.replace("_","-");
 if(s=="D1"||s=="ZYB-D1"||s=="P1"||s=="PAPERANG-P1"||s=="PAPERANG-D1")return 1;
 if(s=="P2"||s=="PAPERANG-P2")return 2;
 return 0;
}
String deviceLabel(){return peer[0]?String(peer):legacy?String("D1"):String("SPP");}
int8_t db[12];volatile int count=0;
volatile bool ready=false,ended=false,blocked=false,sending=false,lost=false,ack=false;
volatile int feeds=0;
volatile uint32_t handle=0;
bool own=false,book=false,testOnly=false,discover=false,ap=false;
int kind=0,offset=0,batch=0,tries=0,channels=0,strong=-127,phase=0,values[14],used=0;
uint32_t due=0,deadline=0,second=0,seq=0,started=0,apEnd=0;
String note,guest,body,stamp,pwd;
WebServer web(80);
bool busy(){return mode==Running;}
bool exclusive(){return own;}
bool known(){return memcmp(addr,"\0\0\0\0\0\0",6)!=0;}
String mac(uint8_t* a){char s[20];snprintf(s,sizeof s,"%02X:%02X:%02X:%02X:%02X:%02X",a[0],a[1],a[2],a[3],a[4],a[5]);return s;}
void status(String msg){note=msg;nextDraw=0;}
void gap(esp_bt_gap_cb_event_t e,esp_bt_gap_cb_param_t*p){
 if(e==ESP_BT_GAP_READ_REMOTE_NAME_EVT&&p->read_rmt_name.stat==ESP_BT_STATUS_SUCCESS){
  auto &v=p->read_rmt_name;
  for(int i=0;i<count;i++)if(!memcmp(devices[i],v.bda,6))copyName(devNames[i],v.rmt_name,37);
  if(!memcmp(addr,v.bda,6))copyName(peer,v.rmt_name,37);
 }
 if(e==ESP_BT_GAP_CFM_REQ_EVT)esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda,stage==Link&&!memcmp(addr,p->cfm_req.bda,6));
 if(e==ESP_BT_GAP_PIN_REQ_EVT){esp_bt_pin_code_t pin={'0','0','0','0'};esp_bt_gap_pin_reply(p->pin_req.bda,stage==Link&&!memcmp(addr,p->pin_req.bda,6),4,pin);}
 if(e==ESP_BT_GAP_AUTH_CMPL_EVT)Serial.printf("D1 auth=%d\n",p->auth_cmpl.stat);
 if(e==ESP_BT_GAP_DISC_STATE_CHANGED_EVT&&p->disc_st_chg.state==ESP_BT_GAP_DISCOVERY_STOPPED)ended=true;
 if(e!=ESP_BT_GAP_DISC_RES_EVT||stage!=Inquiry)return;
 auto&r=p->disc_res;int k=0;while(k<count&&memcmp(devices[k],r.bda,6))k++;
 if(k>=12)return;
 if(k==count){memcpy(devices[k],r.bda,6);db[k]=-127;devNames[k][0]=0;count++;}
 if(discover)for(int j=0;j<r.num_prop;j++){
  auto &prop=r.prop[j];auto val=(uint8_t*)prop.val;
  if(prop.type==ESP_BT_GAP_DEV_PROP_BDNAME)copyName(devNames[k],val,prop.len);
  if(prop.type==ESP_BT_GAP_DEV_PROP_EIR){
   uint8_t len=0;auto s=esp_bt_gap_resolve_eir_data(val,ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME,&len);
   if(!s)s=esp_bt_gap_resolve_eir_data(val,ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME,&len);
   if(s&&len)copyName(devNames[k],s,len);
  }
 }
 for(int j=0;j<r.num_prop;j++)if(r.prop[j].type==ESP_BT_GAP_DEV_PROP_RSSI)db[k]=*(int8_t*)r.prop[j].val;
}
void spp(esp_spp_cb_event_t e,esp_spp_cb_param_t*p){
 if(e==ESP_SPP_DISCOVERY_COMP_EVT){
  Serial.printf("D1 SDP status=%d channels=%d\n",p->disc_comp.status,p->disc_comp.scn_num);
  if(stage==Link&&(!p->disc_comp.scn_num||esp_spp_connect(ESP_SPP_SEC_AUTHENTICATE|ESP_SPP_SEC_ENCRYPT,ESP_SPP_ROLE_MASTER,p->disc_comp.scn[0],addr)))lost=true;
 }
 if(e==ESP_SPP_INIT_EVT)ready=p->init.status==ESP_SPP_SUCCESS;
 if(e==ESP_SPP_OPEN_EVT){
  Serial.printf("D1 SPP open=%d\n",p->open.status);
  if(p->open.status==0&&!memcmp(addr,p->open.rem_bda,6))handle=p->open.handle;else lost=true;
 }
 if(e==ESP_SPP_CLOSE_EVT){Serial.printf("D1 closed status=%d port=%u remote=%d\n",p->close.status,p->close.port_status,p->close.async);handle=0;lost=true;}
 if(e==ESP_SPP_CONG_EVT)blocked=p->cong.cong;
 if(e==ESP_SPP_WRITE_EVT){blocked=p->write.cong;if(p->write.status)lost=true;sending=false;}
 if(e==ESP_SPP_DATA_IND_EVT){
  static uint8_t buf[256];static int n=0;
  for(int i=0;i<p->data_ind.len;i++){
   uint8_t b=p->data_ind.data[i];if(!n&&b!=2)continue;
   buf[n++]=b;if(n<5)continue;
   int size=10+buf[3]+256*buf[4];if(size>256){n=0;continue;}
   if(n==size){
    if(b==3){if(buf[1]==5&&size>=11&&size<=42)ack=true;
     if(buf[1]==7&&size>10){copyName(reported,buf+5,size-10);modelReady=true;}
     if(buf[1]==26&&size==11&&buf[5]==0)feeds++;
     if(buf[1])Serial.printf("D1 rx %d len %d val %d\n",buf[1],size,buf[5]);}
    n=0;
   }
  }
 }
}
bool startBT(){
 if(own)return true;
 if(btStarted())return false;
 esp_bt_controller_config_t c=BT_CONTROLLER_INIT_CONFIG_DEFAULT();c.mode=ESP_BT_MODE_CLASSIC_BT;
 if(esp_bt_controller_mem_release(ESP_BT_MODE_BLE)!=ESP_OK||esp_bt_controller_init(&c)||esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT)||esp_bluedroid_init()||esp_bluedroid_enable())return false;
 esp_bt_io_cap_t cap=ESP_BT_IO_CAP_NONE;
 esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE,&cap,sizeof cap);
 esp_bt_dev_set_device_name("SPF-I PRINT");
 own=true;return !esp_bt_gap_register_callback(gap)&&!esp_spp_register_callback(spp)&&!esp_spp_init(ESP_SPP_MODE_CB);
}
uint8_t packet[970];
bool send(int cmd,int arg){
 int n=cmd==0?(wide?864:960):cmd==4||cmd==6?1:2;
 auto q=packet;q[0]=2;q[1]=cmd;q[2]=cmd?0:arg;q[3]=n;q[4]=n>>8;
 if(cmd){q[5]=arg;q[6]=arg>>8;}
 uint32_t crc=~0x35769521u;
 for(int i=5;i<n+5;i++){crc^=q[i];for(int j=0;j<8;j++)crc=(crc>>1)^((0u-(crc&1))&0xedb88320u);}
 crc=~crc;memcpy(q+n+5,&crc,4);q[n+9]=3;sending=true;
 return esp_spp_write(handle,n+10,q)==ESP_OK;
}
int top;
void dot(int x,int y){if(unsigned(y-top)<20&&unsigned(x)<384)packet[5+(y-top)*48+x/8]|=128>>(x&7);}
void line(int x,int y,int u,int v){
 if(max(y,v)<top||min(y,v)>=top+20)return;
 int d=max(abs(x-u),abs(y-v));if(!d){dot(x,y);return;}
 for(int i=0;i<=d;i++)dot(x+(u-x)*i/d,y+(v-y)*i/d);
}
void clear(int x,int y,int w,int h){
 for(int j=max(top,y);j<min(top+20,y+h);j++)memset(packet+5+(j-top)*48+x/8,0,w/8);
}
void label(int x,int y,String s,int z=1,int xmax=380){
 const auto p0=(const uint8_t*)s.c_str();auto p=p0;int l=x;
 while(*p){
  int a=*p++;auto c=Shelf::utf(a,[&](){return *p?int(*p++):-1;});int w=Shelf::width(c);
  if(c==13)continue;
  if(c==10||x+w*z>xmax){x=l;y+=18*z;if(c==10)continue;}
  if(y>=top+20)break;
  if(y+16*z>top&&c>32){
   auto g=Shelf::glyph(c);
   for(int j=0;j<16*z;j++)for(int i=0;i<w*z;i++)if(g[j/z*2+i/z/8]&(128>>(i/z%8)))dot(x+i,y+j);
  }
  x+=w*z;
 }
}
void barcode(){
 char digits[16];snprintf(digits,sizeof digits,"%010u",seq);
 int code[8]={105},sum=105;
 for(int i=1;i<=5;i++){code[i]=(digits[2*i-2]-48)*10+digits[2*i-1]-48;sum+=i*code[i];}
 code[6]=sum%103;code[7]=106;int x=57;
 for(auto c:code){bool black=true;for(auto p=bar[c];*p;p++,black=!black)
  for(int k=0;k<3*(*p-48);k++,x++)if(black)line(x,700,x,747);}
 label(152,752,digits);
}
void plot(){
 if(kind==1){
  for(int k=-5;k<=5;k++){
   float a=phase*.0174533f+k*.057f;int x=0,y=0;
   for(int i=0;i<=480;i++){
    float t=i*.01308997f;
    int u=192+roundf(149*sinf(3*t+a)+k*1.4f),v=311+roundf(130*sinf(2*t)+k*1.1f);
    if(i)line(x,y,u,v);x=u;y=v;
   }
  }
  for(int j=0;j<14;j++)if(values[j])for(int k=0;k<6;k++)line(64+j*19+k,461,64+j*19+k,461-constrain(100+values[j],1,80)/3);
 }else{
  for(int j=0;j<3;j++){
   int x=0,y=0;float a=.45f+j*1.05f;
   for(int i=0;i<=300;i++){
    float t=.020944f*i;int u=192+155*cosf(t)*cosf(a)-65*sinf(t)*sinf(a),v=310+155*cosf(t)*sinf(a)+65*sinf(t)*cosf(a);
    if(i)line(x,y,u,v);x=u;y=v;
   }
  }
  for(int j=0;j<used;j++){
   float a=2.4f*j+.7f;int r=constrain(-values[j]-15,10,92)*1.45f;
   int x=192+r*cosf(a),y=310+r*sinf(a);line(192,310,x,y);
   for(int k=-4;k<=4;k++)line(x-4,y+k,x+4,y+k);
  }
 }
}
int bands=54;
void raster(int base=-1){
 top=(base<0?batch*20:base)-12;memset(packet+5,0,960);
 if(sketch){
  int bottom=43+sketchRows();
  line(12,5,371,5);label(14,10,"LAPLACE  /  SKETCH");label(272,10,"#"+String(seq));
  line(12,30,371,30);line(12,32,371,32);
  for(int y=max(top,43);y<min(top+20,bottom);y++)
   for(int x=0;x<352;x++)if(pageDot(x*304/352,(y-43)*304/352))dot(16+x,y);
  line(12,bottom+10,371,bottom+10);label(14,bottom+15,"SPF-I   /   FIELD SUPPLY");label(289,bottom+15,"CKAR.FLY");
  return;
 }
 // Independent strips. Never composite live type over the proof's TOTAL or seal.
 for(int y=max(top,0);y<min(top+20,hasInk?1140:1060);y++){
  int src=y<697?y:hasInk?(y>=1124?y-140:-1):y>=881&&y<995?y-48:y>=1044?y-60:-1;
  if(src>=0)memcpy(packet+5+48*(y-top),art[kind==2?2:kind==1?1:0]+48*src,48);
 }
 if(kind==3){
  clear(0,110,384,26);label(100,114,"F I E L D   /   W I R E");
  clear(0,149,384,535);label(10,154,"TELEGRAM   /   "+guest);
  line(8,178,376,178);label(8,192,body,1,376);
 }else if(kind<2){
  clear(0,148,384,325);
  if(top<473&&top+20>148){
   for(int x=16;x<=368;x+=16)for(int y=151;y<=471;y+=16)dot(x,y);
   line(10,311,374,311);line(192,150,192,471);plot();
  }
  clear(272,540,104,137);
  label(303,555,String(used));label(286,602,strong==-127?"N/A":String(strong)+" dBm");
  label(302,648,kind?String(phase)+" deg":"5.12 s");
 }
 clear(0,697,384,73);if(top<770&&top+20>697)barcode();
 line(14,778,369,778);
 label(14,790,guest.length()?guest:"SPF-I / FIELD COPY",guest.length()>18?1:2);
 label(14,834,stamp);
 if(top<854&&top+20>790)for(int i=0;i<4096;i++)if(sprites[i>>3]&(128>>(i&7)))dot(310+i%64,790+i/64);
 line(14,863,369,863);
 clear(0,881,88,6); // old proof's 1 PRINT shares these rows with the seal
 if(hasInk){
  for(int y=max(top,881);y<min(top+20,1066);y++)
   for(int x=0;x<352;x++)if(markAt(x*304/352,(y-881)*160/185))dot(16+x,y);
 }
 int dy=hasInk?80:0;
 label(84,999+dy,"CKAR.FLY   /   FIELD SUPPLY");label(88,1021+dy,"MW @CkarFly       REV. 01");
}

// 8 x 384 -> 12 x 576. Expand backwards to keep the packet in-place.
void wideBand(){
 raster(batch*8);uint8_t row[48];
 for(int y=11;y>=0;y--){
  memcpy(row,packet+5+48*(y*2/3),48);
  uint8_t *out=packet+5+72*y;memset(out,0,72);
  for(int x=0;x<576;x++){int u=x*2/3;if(row[u/8]&(128>>(u%8)))out[x/8]|=128>>(x%8);}
 }
}
void stopAP(){if(ap){web.stop();WiFi.softAPdisconnect(true);WiFi.mode(WIFI_OFF);ap=false;}}
void setClock(uint32_t epoch){
 if(epoch>1700000000&&epoch<2147483647){timeval tv={(time_t)epoch,0};settimeofday(&tv,nullptr);}
}
void phone(){
 if(!own&&btStarted()){mode=Result;status(uiText("请重启后先开手机投稿","Restart, then open phone upload"));return;}
 pwd=String(10000000+esp_random()%90000000);
 if(!WiFi.mode(WIFI_AP)||!WiFi.softAP("SPF-I-PRINT",pwd.c_str(),1,false,1)){mode=Result;status(uiText("热点开启失败","Hotspot failed"));return;}
 static bool registered=false;
 if(!registered){
 web.on("/",HTTP_GET,[](){
 String page=R"HTML(<!doctype html><meta name=viewport content="width=device-width,initial-scale=1"><style>body{background:#ebe7d7;color:#192624;margin:8%;font:16px monospace;max-width:32em}h1{font:italic bold 42px Georgia;border-block:3px double;padding:14px 0}input,textarea,button,select{display:block;width:100%;font:inherit;box-sizing:border-box;padding:12px;margin:7px 0 20px;background:transparent;border:1px solid}button{background:#192624;color:white}</style>SPF-I &nbsp; / &nbsp; FIELD SUPPLY<h1>Dispatch*</h1><form method=post action=/send onsubmit="this.utc.value=Math.floor(Date.now()/1000)"><input type=hidden name=utc>01 / FORMAT<select name=k><option value=0>Constellation — Pass</option><option value=1>Resonance — Wi-Fi</option><option value=2>The Storm</option><option value=3>Telegram — Text</option></select>02 / VISITOR<input name=n maxlength=11 placeholder="Name">03 / TEXT (Telegram only)<textarea name=m rows=5 maxlength=240></textarea><button>Send to SPF-I →</button></form>LOCAL ONLY · Confirm on device)HTML";page.replace("value="+String(kind)+">","value="+String(kind)+" selected>");web.send(200,"text/html; charset=utf-8",page);});
 web.on("/send",HTTP_POST,[](){
 String n=web.arg("n"),m=web.arg("m");int k=web.arg("k").toInt();
 int rows=1;for(int i=0;i<m.length();i++)if(m[i]=='\n')rows++;
 if(mode!=Phone||k<0||k>3||n.length()>33||n.indexOf('\n')>=0||m.length()>720||rows>14||(k==3&&!m.length())){web.send(400,"text/plain","Check length or format.");return;}
 guest=n;kind=k;body=k==3?m:"";setClock(web.arg("utc").toInt());
 web.send(200,"text/plain","Received. Confirm on SPF-I. Wi-Fi will close.");Serial.println("D1 received mobile draft");mode=Preview;apEnd=millis()+1500;nextDraw=0;
 });registered=true;}
 web.begin();mode=Phone;ap=true;apEnd=millis()+300000;status("AP ready");
}
void done(String s,bool ok=false){
 if(!sketch){eraseInk();releaseUndo();}
 if(stage==Inquiry&&!ended)esp_bt_gap_cancel_discovery();
 if(handle)esp_spp_disconnect(handle);
 stage=Idle;mode=Result;status(s);
 if(ok){cue(4096);second=millis()+340;}
}
void beginJob(bool check=false,bool search=false){
 stopAP();discover=search;testOnly=check;batch=tries=feeds=0;lost=blocked=sending=ack=false;
 if(!known()&&!search){mode=Config;status(uiText("请搜索并选择打印机","Find and select a printer"));return;}
 wide=false;reported[0]=0;modelReady=false;
 if(!own&&btStarted()){done(uiText("请重启后开启打印","Restart to print"));return;}
 if(handle){mode=Result;status(uiText("正在断开，请稍后重试","Disconnecting. Try again later."));return;}
 bands=sketch?(sketchRows()+110)/20:hasInk?58:54;mode=Running;used=phase=0;strong=-127;memset(values,0,sizeof values);
 if(!check&&!search){
  time_t t=time(nullptr);char buf[48];
  if(t>1700000000){struct tm tm;gmtime_r(&t,&tm);strftime(buf,sizeof buf,"%Y-%m-%d  %H:%M:%S UTC",&tm);}
  else snprintf(buf,sizeof buf,"UPTIME  %lu s",millis()/1000);
  stamp=buf;
  if(kind==1){
   status("Wi-Fi sampling");
   if(!WiFi.mode(WIFI_STA)){done(uiText("无线采样失败","Radio scan failed"));return;}
   int n=WiFi.scanNetworks(false,true,true,160);
   for(int i=0;i<n;i++){int j=WiFi.channel(i)-1,v=WiFi.RSSI(i);if(j<0||j>=14)continue;
    if(!values[j])used++;
    if(!values[j]||values[j]<v)values[j]=v;
    strong=max(strong,v);phase=(phase+(j+1)*abs(v))%180;}
   WiFi.scanDelete();WiFi.mode(WIFI_OFF);
   Serial.printf("D1 sample=%d channels=%d peak=%d phase=%d\n",n,used,strong,phase);
   if(n<0){done(uiText("采样失败，请重启重试","Scan failed. Restart."));return;}
  }
 }
 if(!startBT()){done(uiText("蓝牙启动失败，请重启","Bluetooth failed. Restart."));return;}
 stage=Radio;status("BT init");deadline=millis()+9000;due=0;
}
void link(){
 stage=Link;status("Pair "+deviceLabel());deadline=millis()+21000;
 if(esp_spp_start_discovery(addr))done(uiText("无法连接 D1","Cannot connect to D1"));
}
void advance(){
 uint32_t now=millis();
 if(lost){done(uiText("连接中断，请检查 D1","Lost connection. Check D1."));return;}
 if(int32_t(now-deadline)>=0){done(uiText("超时，请检查 D1 和纸张","Timeout. Check D1 and paper."));return;}
 if(sending||blocked||int32_t(now-due)<0)return;
 switch(stage){
 case Radio:if(ready){
   if(discover||(!testOnly&&kind==0)){
    ended=false;count=0;stage=Inquiry;deadline=now+14000;status("BT scan");
    if(esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY,4,0))done(uiText("搜索失败","Search failed"));
   }else link();
  }break;
 case Inquiry:if(ended){
   Serial.printf("D1 found %d match=%d\n",int(count),int(std::any_of(devices,devices+int(count),[](uint8_t *p){return !memcmp(p,addr,6);})));if(discover){stage=Idle;mode=Found;offset=0;status(uiText("请选择打印机","Select a printer"));return;}
   for(int i=0;i<count;i++)if(db[i]!=-127){values[used++]=db[i];strong=max(strong,int(db[i]));}
   link();
  }break;
 case Link:if(handle){if(!peer[0])esp_bt_gap_read_remote_name(addr);stage=Settle;due=now+1100;deadline=now+10000;status("SPP connected");}break;
 case Settle:if(!send(4,1)){done(uiText("握手发送失败","Handshake failed"));return;}tries++;stage=Hello;due=now+350;started=now;break;
 case Hello:if(ack){
   stage=Model;started=now;
   if(!legacy&&!send(6,1)){done(uiText("型号查询失败","Model query failed"));return;}
  }else if(now-started>2200){if(tries<2)stage=Settle;else done(uiText("打印机无应答","Printer did not respond"));}break;
 case Model:{
   if(!legacy&&!modelReady&&now-started<1300)break;
   int autoId=legacy?1:detect(reported);
   if(!autoId&&!reported[0])autoId=detect(peer);
   if(profile&&autoId&&profile!=autoId){done(uiText("机型与点宽不符","Wrong print width"));return;}
   if(!profile&&!autoId){done(uiText("未知型号，请手动选点宽","Unknown model. Set width manually."));return;}
   wide=(profile?profile:autoId)==2;
   if(wide)bands=(bands*20+7)/8;
   settings.putBytes("d1peer",addr,6);
   settings.putString("prName",peer);settings.putUChar("prDots",profile);settings.putBool("oldD1",legacy);
   if(testOnly){done(deviceLabel()+(wide?" / 576 OK":" / 384 OK"),true);return;}
   seq=settings.getUInt("d1serial",0)+1;
   if(!settings.putUInt("d1serial",seq)){done(uiText("编号保存失败","Could not save number"));return;}
   Serial.printf("D1 job %u kind %d\n",seq,kind);
   stage=Feed;if(!send(26,wide?15:10)){done(uiText("走纸失败","Paper feed failed"));return;}due=now+500;deadline=now+65000;status("Pre-feed");
  }break;
 case Feed:if(feeds){stage=Lines;status("Printing");}break;
 case Lines:if(wide)wideBand();else raster();if(!send(0,batch)){done(uiText("图像发送失败","Image transfer failed"));return;}
  // RFCOMM write completion does not mean the thermal mechanism has caught up.
  due=millis()+210;if(++batch==bands){stage=Tear;due+=1100;}break;
 case Tear:if(!send(26,wide?204:136)){done(uiText("尾部走纸失败","Final feed failed"));return;}stage=Finish;due=now+500;break;
 case Finish:if(feeds>=2)done(uiText("已发送  /  #","Sent  /  #")+String(seq),true);break;
 default:break;
 }
}
#include "gallery.h"
void open(){Gallery::closeGrid();leavePad();mode=Menu;book=false;guest=body="";enter(PRINT_D1);}
void fromBook(){
 if(!Shelf::file||Shelf::state!=Shelf::READ)return;
 open();book=true;kind=3;mode=Preview;
 uint32_t save=Shelf::cursor;Shelf::cursor=Shelf::mark.pos;
 while(Shelf::cursor<Shelf::after&&body.length()<1200){int c=Shelf::code();if(c<0)break;
  if(c==13)continue;
  if(c<128)body+=(char)c;
  else if(c<2048){body+=(char)(192|(c>>6));body+=(char)(128|(c&63));}
  else{body+=(char)(224|(c>>12));body+=(char)(128|((c>>6)&63));body+=(char)(128|(c&63));}
 }
 Shelf::cursor=save;
}
void back(){
 if(busy())return;
 if(mode==GalleryGrid){Gallery::closeGrid();mode=Gallery::saving?Proof:PadHome;Gallery::info="";nextDraw=0;return;}
 if(mode==ReplaceArt){mode=GalleryGrid;nextDraw=0;return;}
 if(mode==SizePanel){mode=Sign;nextDraw=0;return;}
 if(sketch){
  if(mode==Sign&&!hasInk&&!undoCount){leavePad();mode=PadHome;}
  else mode=mode==Sign?Discard:Sign;
  nextDraw=0;return;
 }
 eraseInk();releaseUndo();if(mode==Sign){mode=Preview;nextDraw=0;return;}
 stopAP();guest=body="";
 if(book){book=false;Shelf::dirty=true;Shelf::usedAt=millis();enter(INBOX);return;}
 if(mode==Menu)enter(FIELD_TOOLS);else mode=Menu;
}
const char* names[]={"Constellation","Resonance","The Storm","Telegram"};
void tap(int x,int y){
 if(busy())return;
 if(mode==Menu&&y>=39&&y<205){
  int r=2*((min(y,203)-39)/55)+(x>=160);guest=body="";book=false;
  if(r==5){mode=Config;return;}
  if(r==3){kind=4;mode=PadHome;nextDraw=0;return;}
  kind=r==0?1:r==1?2:r==2?0:3;mode=Choose;
 }else if(mode==PadHome&&y>=42&&y<=199){
  if(x>=160)Gallery::grid(false);
  else if(!newPad()){mode=Result;status(uiText("内存不足，请重启","Low memory. Restart."));}
 }else if(mode==GalleryGrid){
  Gallery::pick(x,y);
 }else if(mode==ReplaceArt&&y>=117&&y<=185){
  if(x<160)mode=GalleryGrid;else Gallery::storeAt(Gallery::selected);
 }else if(mode==Choose){
  if(y>=76&&y<127){if(kind==3){Shelf::launch();return;}mode=Preview;}
  else if(y>=139&&y<=199)phone();
 }else if(mode==Preview&&y>=158&&y<=201){
  if(x<140){stopAP();if(!prepareInk()||!prepareUndo()){mode=Result;status(uiText("内存不足","Low memory"));return;}mode=Sign;px=py=-1;}else if(x>=148)beginJob();
 }else if(mode==Sign){
  if(y<24){
   if(x>=273)variablePen=!variablePen;
   else if(x>=147){tone=min(3,(x-147)/31);eraser=false;}
   else if(x>=109)undoStroke();
   else if(x>=41&&selectTool(x>=75))mode=SizePanel;
  }
  if(sketch&&y>=193&&y<=237){
   px=py=-1;
   if(x<44)scrollY=max(0,scrollY-120);
   else if(x<88)scrollY=min(480,scrollY+120);
   else if(x<140&&hasInk)mode=Wipe;
   else if(x>=140&&x<219&&hasInk){Gallery::info="";mode=Proof;}
  }else if(y>=193&&y<=237&&x<102)eraseInk();
  else if(y>=193&&y<=237&&x>=111&&x<214)mode=Preview;
 }else if(mode==SizePanel){
  if(y>=166&&y<=220){
   if(x>=157)(eraser?rubberR:brushR)=editR;
   mode=Sign;
  }else if(y>=140&&y<166){
   if(x<70)editR=max(minR(),editR-1);
   if(x>250)editR=min(capR(),editR+1);
  }
 }else if(mode==Proof){
  if(y>=206&&x<218)mode=Sign;
  if(x>=148&&y>=44&&y<94)Gallery::grid(true);
  else if(x>=148&&y>=96&&y<146)Gallery::exportCard();
  else if(x>=148&&y>=148&&y<201){
   if(!known()){mode=Result;status(uiText("请先在设置中配对","Pair in settings first"));}else beginJob();
  }
 }else if((mode==Wipe||mode==Discard)&&y>=117&&y<=185){
  if(x<160)mode=Sign;
  else if(mode==Wipe){eraseInk();mode=Sign;}
  else{leavePad();mode=PadHome;}
 }
 else if(mode==Config){
  if(y>=81&&y<123)beginJob(true,true);
  else if(y>=125&&y<165)beginJob(true);
  else if(y>=167&&y<=205){if(x<192)profile=(profile+1)%3;else ESP.restart();}
 }else if(mode==Found){
  if(y>=205&&x<160)offset=offset+4<count?offset+4:0;
  else if(y>=41&&y<201){int j=offset+(y-41)/40;if(j<count){
   if(memcmp(addr,devices[j],6))legacy=false;
   memcpy(addr,devices[j],6);strcpy(peer,devNames[j]);beginJob(true);}}
 }
 nextDraw=0;
}
void draw(){
 using Shelf::text;using Shelf::btn;
 sheet(mode==Menu?1:2);
 if(mode==Menu){
  text(15,215,known()?deviceLabel():"NO PRINTER",216);
 }else if(mode==PadHome){
  btn(10,45,146,152,"");btn(164,45,146,152,"");
  rect(81,72,4,40);rect(63,90,40,4);
  for(int k=0;k<4;k++){int x=215+25*(k%2),y=71+23*(k/2);rect(x,y,20,18);rect(x+2,y+2,16,14,0);}
  text(67,132,uiText("新建","New"));text(221,132,uiText("画廊","Gallery"));
  if(!englishUI){text(71,160,"NEW");text(209,160,"GALLERY");}text(12,215,uiText("涂鸦  /  SKETCH","Sketch pad"));
 }else if(mode==GalleryGrid){Gallery::draw();
 }else if(mode==ReplaceArt){
  text(26,66,uiText("覆盖作品  #","Overwrite drawing #")+String(Gallery::selected+1)+uiText(" ？","?"));
  btn(10,117,144,68,uiText("取消","Cancel"));btn(166,117,144,68,uiText("覆盖","Overwrite"));
 }else if(mode==Choose){
  text(15,46,names[kind]);btn(12,76,295,51,kind==3?uiText("收件箱  /  选页打印","Inbox / Print a page"):uiText("本机生成","Generate here"));
  btn(12,139,295,54,uiText("手机投稿  /  Wi-Fi","Phone upload / Wi-Fi"));
 }else if(mode==Phone){
  text(12,45,"Wi-Fi   SPF-I-PRINT");text(12,79,"PASS    "+pwd);text(12,114,"http://192.168.4.1");
  text(12,157,uiText("手机连接后打开网址","Open this URL on your phone."));text(12,182,uiText("五分钟后自动关闭","Closes after five minutes."));
 }else if(mode==Config){
  text(14,40,known()?deviceLabel():uiText("请先搜索打印机","Search for a printer first"));if(known())text(14,60,mac(addr));
  btn(12,81,293,40,uiText("搜索蓝牙打印机","Find Bluetooth printers"));btn(12,125,293,39,uiText("配对测试  /  不走纸","Test pairing / No paper feed"));
  btn(12,167,176,36,profile==0?uiText("点宽  /  AUTO","Width / AUTO"):profile==1?uiText("点宽  /  384","Width / 384"):uiText("点宽  /  576","Width / 576"));btn(194,167,111,36,uiText("重启","Restart"));
 }else if(mode==Found){
  if(!count)text(12,80,uiText("未找到设备","No devices found"));
  for(int i=offset;i<min(int(count),offset+4);i++){
   int y=41+40*(i-offset);text(15,y,devNames[i][0]?devNames[i]:uiText("未提供名称","Unnamed"));
   text(15,y+18,mac(devices[i]),220,3);if(db[i]!=-127)text(232,y+18,String(db[i])+" dBm");rect(12,y+36,296,1,3);
  }
  text(12,214,uiText("下一页","Next"));
 }else if(mode==Sign){
  memset(pixels,0,sizeof pixels);paintBar();
  rect(5,23,310,166);rect(6,24,308,164,0);
  if(!sketch)for(int i=12;i<308;i+=6)rect(i,157,2,1,3);
  for(int y=0;y<160;y++)for(int x=0;x<304;x++){int c=lcdInk(x,y);if(c)rect(8+x,26+y,1,1,c);}
  if(sketch){
   for(int i=0;i<2;i++){
    btn(3+44*i,194,40,43,"");int xx=23+44*i,dir=i?1:-1;
    int c=scrollY==i*480?4:1;
    rect(xx-1,206,3,19,c);
    for(int k=0;k<=8;k++)rect(xx-k,214+dir*(9-k),2*k+1,2,c);
   }
   btn(91,194,46,43,uiText("清空","Clear"));
   rect(141,194,76,43);text(englishUI?166:173,207,uiText("完成","Done"),216,0);
   for(int i=0;i<6;i++)rect(149+i,214+i,3,3,0);
   for(int i=0;i<13;i++)rect(154+i,219-i,3,3,0);
  }else{btn(9,195,92,42,uiText("清空","Clear"));btn(111,195,103,42,uiText("完成","Done"));}
 }else if(mode==SizePanel){
  memset(pixels,0,sizeof pixels);sizePanel();
 }else if(mode==Proof){
  int step=max(3,(extent+146)/147);
  int w=304/step;
  rect(72-w/2,44,w+6,157);rect(73-w/2,45,w+4,155,0);
  for(int y=0;y<extent;y+=step)for(int x=0;x<304;x+=step){
   int sum=0,area=0;
   for(int j=y;j<min(extent,y+step);j++)for(int i=x;i<min(304,x+step);i++){sum+=pageDot(i,j);area++;}
   if(sum)rect(75-w/2+x/step,49+y/step,1,1,sum*8>=7*area?1:sum*8>=5*area?2:sum*8>=3*area?3:5);
  }
  btn(148,44,157,48,uiText("保存到画廊","Save to gallery"));btn(148,96,157,48,uiText("导出到 TF 卡","Export to card"));
  btn(148,148,157,50,uiText("确认打印","Print"));
  text(12,215,Gallery::info.length()?Gallery::info:uiText("返回继续画","Back to canvas"),218);
 }else if(mode==Wipe||mode==Discard){
  text(28,65,mode==Wipe?uiText("清空整张画布？","Clear the canvas?"):uiText("退出并丢弃画布？","Discard drawing and exit?"));
  btn(10,117,144,68,uiText("继续画","Keep drawing"));btn(166,117,144,68,uiText("确认","Confirm"));
 }else if(mode==Preview){
  text(12,44,String(names[kind])+"   "+guest);text(12,70,kind==3?body:"SPF-I  /  FIELD SUPPLY");
  if(kind==3){text(12,98,String(body.length())+" bytes");text(12,126,book?uiText("打印当前页","Print this page"):uiText("打印手机来稿","Print phone upload"));}
  else text(12,110,kind==1?"Wi-Fi   /   RSSI":kind==0?"Bluetooth   /   RSSI":"Inverted rainfall");
  if(hasInk){
   rect(203,96,106,56,0);
   for(int y=0;y<160;y+=3)for(int x=0;x<304;x+=3){int c=lcdInk(min(303,x+1),min(159,y+1));if(c)rect(205+x/3,97+y/3,1,1,c);}
  }
  btn(12,158,127,43,hasInk?uiText("修改签名","Edit signature"):uiText("签名","Sign"));btn(148,158,159,43,uiText("确认打印","Print"));
 }else if(mode==Running){
  int f=(millis()/420)%2;
  auto b=sprites+(10+f)*512;
  for(int i=0;i<4096;i++)if(b[i/8]&(128>>(i%8)))rect(12+i%64*2,49+i/64*2+3*f,2,2);
  rect(166,54,130,47);rect(175,65,112,26,0);rect(181,86,100,11+batch*85/bands,0);
  for(int i=0;i<batch;i+=4)rect(191,92+i*85/bands,i%3?80:48,2);
  if(!discover)text(15,181,deviceLabel());
  rect(0,204,320,36,0);text(15,211,note+"  "+String(batch*100/bands)+"%");
 }else{text(15,88,note);text(15,126,deviceLabel());if(sketch)text(15,163,uiText("返回画布可再打印","Back to canvas to print again"));}
}
void tick(){
 static bool init=false;
 if(!init){init=true;if(settings.isKey("d1peer")&&settings.getBytesLength("d1peer")==6){
  settings.getBytes("d1peer",addr,6);legacy=settings.getBool("oldD1",true);profile=settings.getUChar("prDots",0);
  if(settings.isKey("prName"))settings.getString("prName","").toCharArray(peer,sizeof peer);
 }Serial.println("D1 ready");}
 if(mode==Found&&screen==PRINT_D1&&int32_t(millis()-due)>=0){
  while(lookup<count&&devNames[lookup][0])lookup++;
  if(lookup<count){esp_bt_gap_read_remote_name(devices[lookup++]);due=millis()+1600;}
 }else if(mode!=Found)lookup=0;
 if(second&&int32_t(millis()-second)>=0){second=0;cue(4096);}
 if(ap&&screen!=PRINT_D1)stopAP();
 if(ap){if(int32_t(millis()-apEnd)>=0){stopAP();if(mode==Phone)mode=Menu;}else web.handleClient();}
 if(busy())advance();
}
}
