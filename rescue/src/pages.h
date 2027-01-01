#pragma once
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <sys/time.h>
#include "trust.h"
static const char url[]="https://spe-i-cyd-gitcheck.pages.dev/firmware/SPFI.UPD";
static const char mirror[]="https://spf-i.zer0code.cn/firmware/SPFI.UPD";
static const size_t pkgSize=112+limit;
class Sink:public Stream {
 public:
 bool failed=false;
 int available()override{return 0;}
 int read()override{return -1;}
 int peek()override{return -1;}
 void flush()override{}
 size_t write(uint8_t b)override{return write(&b,1);}
 size_t write(const uint8_t* b,size_t n)override{
  if(failed||received+n>pkgSize){failed=true;return 0;}
  auto last=received/262144;
  if(!chunk(const_cast<uint8_t*>(b),n)){failed=true;return 0;}
  if(last!=received/262144)Serial.printf("PAGES bytes=%u\n",received);
  delay(1);return n;
 }
};
static bool fetchSigned(const char *source){
 abortStream();received=0;alreadyCurrent=false;online=false;
 WiFiClientSecure tls;
 tls.setCACert(roots);tls.setHandshakeTimeout(20);
 HTTPClient http;http.setConnectTimeout(15000);http.setTimeout(20000);
 if(!http.begin(tls,source))return false;
 http.addHeader("Accept-Encoding","identity");
 int status=http.GET();
 Serial.printf("PAGES https=%d size=%d heap=%u\n",status,http.getSize(),ESP.getFreeHeap());
 if(status!=200||(http.getSize()!=-1&&(http.getSize()<1136||http.getSize()>(int)pkgSize))){http.end();return false;}
 Sink sink;
 online=true;int count=http.writeToStream(&sink);online=false;http.end();
 Serial.printf("PAGES total=%d verified-header=%d\n",count,(int)writing);
 bool ok=!sink.failed&&count>0&&count==(int)received&&finishStream();
 abortStream();return ok;
}
static char name[33]={},pass[64]={};
static bool requested=false;
static uint32_t utc=0;
static String formToken;
static void webUpdate(){
 if(reboot||!Portal::local()||!formToken.length()||web.arg("session")!=formToken||!web.arg("ssid").length()||
    web.arg("ssid").length()>32||web.arg("pw").length()>63){
  web.send(400,"text/plain; charset=utf-8","请刷新页面后重试。网络名称最多 32 字节，密码最多 63 字节。");return;
 }
 web.arg("ssid").toCharArray(name,sizeof name);web.arg("pw").toCharArray(pass,sizeof pass);
 utc=0;requested=true;
 web.send(200,"text/plain; charset=utf-8","正在连接网络。手机断开设备热点属于正常现象，请看设备屏幕并保持供电。");
}
static bool pages(){
 if(reboot)return false;
 if(!requested){
 if(!Serial.available()||reboot)return false;
 if(Serial.read()!='!')return false;
 char magic[5]={};Serial.setTimeout(1800);
 if(Serial.readBytes(magic,4)!=4||strcmp(magic,"CF19"))return false;
 uint8_t sizes[2];
 if(Serial.readBytes((char*)sizes,2)!=2||sizes[0]<1||sizes[0]>32||sizes[1]>63||
    Serial.readBytes((char*)&utc,4)!=4)return false;

 if(Serial.readBytes(name,sizes[0])!=sizes[0]||Serial.readBytes(pass,sizes[1])!=sizes[1])return false;

 }else delay(550);
 if(utc){
 timeval ts={(time_t)utc,0};settimeofday(&ts,nullptr);}
 Portal::stop();web.stop();WiFi.softAPdisconnect(true);delay(200);
 password="";show("CONNECTING",0);
 WiFi.persistent(false);WiFi.mode(WIFI_STA);WiFi.begin(name,pass);
 memset(pass,0,sizeof pass);memset(name,0,sizeof name);
 Serial.println("PAGES joining");
 for(int i=0;i<100&&WiFi.status()!=WL_CONNECTED;i++)delay(200);
 Serial.printf("PAGES wifi=%u\n",(unsigned)WiFi.status());
 if(WiFi.status()==WL_CONNECTED){
  if(!utc){
   show("SYNC CLOCK",0);configTime(0,0,"time.cloudflare.com","pool.ntp.org","ntp.aliyun.com");
   for(int i=0;i<100&&time(nullptr)<1700000000;i++)delay(150);
  }
  show("CHECKING HTTPS",0);
  bool ok=fetchSigned(url);
  if(!ok&&!alreadyCurrent&&!reboot&&WiFi.status()==WL_CONNECTED){
   show("MIRROR",0);Serial.println("PAGES retry mirror");
   ok=fetchSigned(mirror);
  }
  if(ok){Serial.println("PAGES verified and selected V19");return true;}
 }
 if(alreadyCurrent){show("UP TO DATE",100);delay(2000);if(bootApp())return true;}
 Serial.println("PAGES failed / returning to REC");
 show(WiFi.status()==WL_CONNECTED?"UPDATE FAILED":"WIFI FAILED",0);delay(3500);ESP.restart();return true;
}
