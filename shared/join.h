#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <qrcode.h>

// One temporary AP at a time. Different prefixes prevent cached keys crossing modes.
namespace Join {
static DNSServer dns;
static bool listening;
static char name[13],key[13];
static uint32_t qr[29];
static int modules;
constexpr int left=6,top=36,box=148;
static bool local(WebServer &w){
 const String h=w.hostHeader();
 return h=="192.168.4.1"||h=="192.168.4.1:80";
}
static void redirect(WebServer &w){
 w.sendHeader("Cache-Control","no-store");
 if((w.method()!=HTTP_GET&&w.method()!=HTTP_HEAD)||local(w)){
  w.send(404,"text/plain","Not found");return;
 }
 w.sendHeader("Location","http://192.168.4.1/",true);
 w.send(302,"text/plain","Open http://192.168.4.1/");
}
static void portal(WebServer &w){
 dns.setTTL(0);listening=dns.start(53,"*",WiFi.softAPIP());
 w.onNotFound([&w](){redirect(w);});
}
static void stop(){if(listening)dns.stop();listening=false;}
static void tick(){if(listening)dns.processNextRequest();}
static bool begin(char role){
 uint8_t mac[6];
 if(esp_efuse_mac_get_default(mac)!=ESP_OK)return false;
 snprintf(name,sizeof name,"SPF-%c-%02X%02X%02X",role,mac[3],mac[4],mac[5]);
 WiFi.persistent(false);
 if(!WiFi.mode(WIFI_AP))return false;
 for(int i=0;i<12;i++)key[i]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789"[esp_random()%32];
 if(!WiFi.softAP(name,key,1,false,1)){WiFi.mode(WIFI_OFF);return false;}
 modules=0;
 char payload[64];snprintf(payload,sizeof payload,"WIFI:T:WPA;S:%s;P:%s;;",name,key);
 esp_qrcode_config_t cfg=ESP_QRCODE_CONFIG_DEFAULT();
 cfg.max_qrcode_version=3;cfg.qrcode_ecc_level=ESP_QRCODE_ECC_MED;
 cfg.display_func=[](esp_qrcode_handle_t code){
  int n=esp_qrcode_get_size(code);if(n<=0||n>29)return;
  modules=n;memset(qr,0,sizeof qr);
  for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(esp_qrcode_get_module(code,x,y))qr[y]|=1u<<x;
 };
 esp_qrcode_generate(&cfg,payload);
 return true;
}
enum Mark {Camera,Wireless,Browser,Power};
template<class Fill> static void icon(int x,int y,Mark mark,Fill fill){
 static const uint16_t bits[][12]={
  {0x0f0,0x198,0xfff,0x801,0x8f1,0x909,0x909,0x909,0x8f1,0x801,0xfff,0},
  {0,0x1f8,0x606,0x801,0x0f0,0x30c,0x402,0x0f0,0x108,0,0x060,0x060},
  {0xfff,0x801,0xab1,0x801,0xfff,0x801,0x801,0x801,0x801,0x801,0xfff,0},
  {0x108,0x108,0x108,0x7fe,0x402,0x402,0x402,0x204,0x1f8,0x060,0x060,0x060}
 };
 for(int j=0;j<12;j++)for(int i=0;i<12;i++)if(bits[mark][j]&(2048>>i))fill(x+2*i,y+2*j,2,2);
}
template<class Fill,class Text> static void draw(bool en,Fill fill,Text text){
 if(modules){
  int pad=(box-4*modules)/2;
  for(int y=0;y<modules;y++)for(int x=0;x<modules;x++)
   if(qr[y]&(1u<<x))fill(left+pad+x*4,top+pad+y*4,4,4);
 }else text(11,96,en?"USE WI-FI":"请手动连接");
 icon(160,43,Camera,fill);text(190,47,en?"SCAN CODE":"相机扫码");
 text(160,73,en?"TAP JOIN":"点击加入网络");
 fill(160,98,148,1);
 icon(160,105,Wireless,fill);text(190,109,en?"OR JOIN":"手动连接");
 text(160,135,name);text(160,157,key);
 icon(11,181,Browser,fill);text(42,185,en?"NO PAGE":"未弹窗请打开");
 text(165,185,"192.168.4.1");
}
}
