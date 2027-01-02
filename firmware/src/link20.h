// SPDX-License-Identifier: GPL-3.0-only
// SPF-I V20 lab, 2027-01-02. Original credits in about.h and TERMS.md.
#pragma once
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <cJSON.h>
#include <DNSServer.h>
#include <qrcode.h>
namespace Link20 {
constexpr int MAXTXT=96;
struct Frame {uint8_t mac[6]; int size;char buf[251];};
struct Msg {char from[13]; uint32_t seq; char body[97];uint8_t* pic;};
struct Peer {char addr[13]; uint32_t at;};
static QueueHandle_t queue;
static bool on,phone,unread;
static char me[13],ssid[26],pwd[13],target[13]="SELF",out[251],remote[13];
static Msg *mail;
static Peer peers[6];
static int count,index,tries;
static char line[251];static int len=0;
static uint32_t seq,due,hello,alarm,expiry;
static const char *status="OFF";
static WebServer server(80);
enum Page {Desk,Read,Write,Keys,Nearby,Mobile,Pad};
static Page page=Desk;
static String draft;
static const uint8_t all[6]={255,255,255,255,255,255};
void format(char* dst,const uint8_t* m){
 snprintf(dst,13,"%02X%02X%02X%02X%02X%02X",m[0],m[1],m[2],m[3],m[4],m[5]);
}
bool macOf(const char* s,uint8_t* m){
 if(strlen(s)!=12||strspn(s,"0123456789ABCDEF")!=12)return false;
 for(int i=0;i<6;i++){char pair[]={s[i*2],s[i*2+1],0};m[i]=strtoul(pair,nullptr,16);}
 return !(m[0]&1)&&strcmp(s,"000000000000");
}
void rx(const uint8_t* src,const uint8_t* data,int n){
 if(n<2||n>250)return;
 Frame f={};f.size=n;memcpy(f.mac,src,6);memcpy(f.buf,data,n);xQueueSend(queue,&f,0);
}
bool radio(const char *to,const char *wire,int bytes=0){
 if(!on)return false;
 uint8_t dst[6];
 if(!strcmp(to,"ALL"))memcpy(dst,all,6);
 else if(!macOf(to,dst))return false;
 if(!esp_now_is_peer_exist(dst)){
  esp_now_peer_info_t p={};memcpy(p.peer_addr,dst,6);p.channel=1;p.ifidx=WIFI_IF_STA;
  esp_now_peer_num_t num={};esp_now_get_peer_num(&num);
  if(num.total_num>=16){esp_now_peer_info_t first={};if(esp_now_fetch_peer(true,&first)==ESP_OK)esp_now_del_peer(first.peer_addr);}
  if(esp_now_add_peer(&p)!=ESP_OK)return false;
 }
 return esp_now_send(dst,(const uint8_t*)wire,bytes?bytes:strlen(wire))==ESP_OK;
}
bool textOK(const char* s){
 size_t n=strlen(s);if(!n||n>MAXTXT)return false;
 auto p=(const uint8_t*)s;
 while(*p){
  unsigned a=*p++; if(a<32||a==127||a>=240)return false;
  if(a<128)continue;
  if(a<194||(a==224&&*p<160)||(a==237&&*p>=160))return false;
  for(int i=0;i<(a<224?1:2);i++)if((*p++&192)!=128)return false;
 }
 return true;
}
String quote(const char* s){
 String v="\"";while(*s){if(*s=='"'||*s=='\\')v+='\\';v+=*s++;}return v+"\"";
}
void learn(const char *src){
 int best=0;for(int i=0;i<6;i++){
  if(!strcmp(peers[i].addr,src)){peers[i].at=millis();return;}
  if(!peers[i].addr[0]||millis()-peers[i].at>millis()-peers[best].at)best=i;
 }
 strcpy(peers[best].addr,src);peers[best].at=millis();
}
void receive(const char* src,uint32_t id,const char* body,uint8_t* pic=nullptr){
 for(int i=0;i<count;i++)if(mail[i].seq==id&&!strcmp(src,mail[i].from)){free(pic);return;}
 free(mail[7].pic);
 memmove(mail+1,mail,7*sizeof(Msg));count=min(8,count+1);
 strcpy(mail[0].from,src);strcpy(mail[0].body,body);mail[0].seq=id;mail[0].pic=pic;
 if(page==Read)index=min(index+1,count-1);
 unread=true;
 Serial.printf("[\"SPF1\",\"rx\",%u,\"%s\",%s]\n",id,src,quote(body).c_str());
 alarm=millis();
 nextDraw=0;
}
void result(const char *s){
 status=s;Serial.printf("[\"SPF1\",\"status\",%u,\"%s\",\"\"]\n",seq,s);
 nextDraw=0;
}
#include "sketch20.h"
#include "portal20.h"
bool packet(const char*,const char*);
bool send(const char *to,const char *body){
 uint8_t tmp[6];
 if(!on||txPart>=0||tries||!textOK(body))return false;
 bool self=!strcmp(to,"SELF"),group=!strcmp(to,"ALL");
 if(!self&&!group&&(!macOf(to,tmp)||!strcmp(to,me)))return false;
 seq=esp_random()%2147483646+1;
 int n=snprintf(out,sizeof out,"[\"SPF1\",\"msg\",%u,\"%s\",%s]",seq,to,quote(body).c_str());
 if(n<1||n>250)return false;
 if(self){if(!packet(out,"SELF"))return false;result("LOOP");return true;}
 if(!radio(to,out)){result("ERROR");return false;}
 if(group)result("BROADCAST");
 else{strcpy(remote,to);tries=1;due=millis()+700;result("WAIT");}
 return true;
}
// A flat JSON array only. Reject nested containers before calling cJSON.
bool packet(const char* wire,const char* src){
 int n=strlen(wire);if(n<10||n>250||*wire!='['||strstr(wire,"\\u0000"))return false;
 bool q=false;
 for(int i=1;i<n;i++){
  char k=wire[i];if(q&&k=='\\'){i++;continue;}
  if(k=='"')q=!q;
  if(!q&&(k=='['||k=='{'))return false;
 }
 cJSON *a=cJSON_ParseWithOpts(wire,nullptr,true);if(!a)return false;
 struct Guard {cJSON *p;~Guard(){cJSON_Delete(p);}} guard{a};
 if(!cJSON_IsArray(a)||cJSON_GetArraySize(a)!=5)return false;
 auto str=[&](int i){return cJSON_GetStringValue(cJSON_GetArrayItem(a,i));};
 auto x=cJSON_GetArrayItem(a,2);auto kind=str(1),to=str(3),body=str(4);
 if(!str(0)||strcmp(str(0),"SPF1")||!kind||!to||!body||!cJSON_IsNumber(x)||x->valuedouble!=x->valueint||x->valueint<0)return false;
 unsigned id=x->valueint;
 if(!src)return !strcmp(kind,"send")&&id==0&&send(to,body);
 if(!strcmp(src,"SELF")){
  if(strcmp(kind,"msg")||strcmp(to,"SELF")||!id||!textOK(body))return false;
  receive(src,id,body);return true;
 }
 bool direct=!strcmp(to,me);
 if(!direct&&strcmp(to,"ALL"))return false;
 if(!strcmp(kind,"hi")&&!id&&!direct&&!*body){learn(src);return true;}
 if(!id)return false;
 if(!strcmp(kind,"ack")&&direct&&tries&&id==seq&&!strcmp(remote,src)&&!*body){
  tries=0;result("ACK");return true;
 }
 if(strcmp(kind,"msg")||!textOK(body))return false;
 learn(src);
 if(direct){char buf[90];snprintf(buf,sizeof buf,"[\"SPF1\",\"ack\",%u,\"%s\",\"\"]",id,src);radio(src,buf);}
 receive(src,id,body);return true;
}
#include "mobile20.h"
void stop(){
 if(!on)return;
 if(phone)endPhone();
 esp_now_unregister_recv_cb();esp_now_deinit();WiFi.mode(WIFI_OFF);
 free(txPic);txPic=nullptr;free(rxPic);rxPic=nullptr;len=0;tries=0;txPart=-1;rxId=rxMask=0;on=false;status="OFF";strcpy(target,"SELF");memset(peers,0,sizeof peers);
}
void start(){
 if(on)return;
 if(btStarted()||D1::ap){status="BT BUSY";return;}
 if(!mail)mail=(Msg*)calloc(8,sizeof(Msg));
 if(!mail){status="LOW RAM";return;}
 if(!queue)queue=xQueueCreate(6,sizeof(Frame));
 if(!queue){status="LOW RAM";return;}
 xQueueReset(queue);WiFi.persistent(false);WiFi.setAutoReconnect(false);
 if(!WiFi.mode(WIFI_STA)){status="NO WIFI";return;}
 WiFi.disconnect(false,false);WiFi.setSleep(false);
 uint8_t m[6];
 if(esp_wifi_get_mac(WIFI_IF_STA,m)!=ESP_OK||esp_wifi_set_channel(1,WIFI_SECOND_CHAN_NONE)!=ESP_OK||esp_now_init()!=ESP_OK){
  WiFi.mode(WIFI_OFF);status="RADIO ERR";return;
 }
 format(me,m);on=true;
 if(esp_now_register_recv_cb(rx)!=ESP_OK){stop();status="RX ERR";return;}
 status="READY";hello=millis();
 Serial.printf("[\"SPF1\",\"ready\",0,\"%s\",\"\"]\n",me);
}
void tick(){
 if(!on)return;
 if(screen==PRINT_D1||screen==BT_MENU){stop();return;}
 if(phone){Portal::tick();if(int32_t(millis()-expiry)>=0)endPhone();else server.handleClient();}

 for(int i=0;i<64&&Serial.available();i++){
  int c=Serial.read();if(c=='\r')continue;
  if(c=='\n'){if(len&&len<=250){line[len]=0;if(!packet(line,nullptr))Serial.println("[\"SPF1\",\"error\",0,\"\",\"\"]");}len=0;}
  else if(len<250&&c>0)line[len++]=c;else len=251;
 }
 Frame f;
 for(int i=0;i<3&&xQueueReceive(queue,&f,0);i++){char src[13];format(src,f.mac);if(!strcmp(src,me))continue;
  if(f.buf[0]=='['&&!memchr(f.buf,0,f.size))packet(f.buf,src);
  else inkFrame(src,(uint8_t*)f.buf,f.size);
 }
 inkTick();auto now=millis();
 if(int32_t(now-hello)>=0){radio("ALL","[\"SPF1\",\"hi\",0,\"ALL\",\"\"]");hello=now+4500+esp_random()%1000;}
 if(tries&&int32_t(now-due)>=0){
  if(tries>=3){tries=0;result("NO ACK");}
  else{radio(remote,out);tries++;due=now+700;}
 }
}
#include "link_ui.h"
}
