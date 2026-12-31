// SPF-I recovery, GPL-3.0-only, Zhuym07 / CkarFly
#include <Arduino.h>
#include <SD.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include "key.h"
#include "display.h"
WebServer web(80);
Preferences pref;
const esp_partition_t* target;
constexpr unsigned limit=0x2a0000;
constexpr char uploadPath[]="/SPFI.NET";
constexpr char localPath[]="/SPFI.UPD";
struct Header {char magic[8];uint32_t rev,len;uint8_t digest[32],sig[64];};
static_assert(sizeof(Header)==112);
static uint8_t block[4096];
File incoming;
bool mounted,transfer,ready;
uint32_t revision,received,reboot;
uint32_t idleSince;
String info="Select a signed SPFI.UPD";
void led(int p){for(int i:{4,16,17})digitalWrite(i,i!=p);}
bool valid(const Header &h){
 if(memcmp(h.magic,"SPFIOTA1",8)||h.len<1024||h.len>limit||h.rev<max(190000U,pref.getUInt("rev",190000)))return false;
 uint8_t digest[32];
 mbedtls_pk_context ctx;mbedtls_pk_init(&ctx);
 mbedtls_mpi r,s;mbedtls_mpi_init(&r);mbedtls_mpi_init(&s);
 bool ok=!mbedtls_sha256_ret((const uint8_t*)&h,48,digest,0)&&
  !mbedtls_pk_parse_public_key(&ctx,pubKey,sizeof pubKey)&&
  !mbedtls_mpi_read_binary(&r,h.sig,32)&&!mbedtls_mpi_read_binary(&s,h.sig+32,32);
 if(ok){auto ec=mbedtls_pk_ec(ctx);ok=!mbedtls_ecdsa_verify(&ec->grp,digest,32,&ec->Q,&r,&s);}
 mbedtls_mpi_free(&r);mbedtls_mpi_free(&s);mbedtls_pk_free(&ctx);return ok;
}
bool streamApp(File& f,const Header& h,esp_ota_handle_t *out){
 mbedtls_sha256_context c;mbedtls_sha256_init(&c);
 bool ok=!mbedtls_sha256_starts_ret(&c,0);
 for(unsigned pos=0;ok&&pos<h.len;){
  size_t n=min((unsigned)sizeof block,h.len-pos);
  ok=f.read(block,n)==n&&(pos||block[0]==0xe9)&&!mbedtls_sha256_update_ret(&c,block,n);
  if(ok&&out)ok=esp_ota_write(*out,block,n)==ESP_OK;
  if(out&&pos/131072!=(pos+n)/131072)show("WRITING APP",(pos+n)*100/h.len);
  pos+=n;delay(1);
 }
 uint8_t sum[32];ok=ok&&!mbedtls_sha256_finish_ret(&c,sum)&&!memcmp(sum,h.digest,32);
 mbedtls_sha256_free(&c);return ok;
}
bool bootApp(){
 if(esp_ota_set_boot_partition(target)!=ESP_OK)return false;
 show("RESTARTING",100);led(16);reboot=millis()+1800;return true;
}
bool check(const char *path,bool install){
 File f=SD.open(path,FILE_READ);Header h;
 if(!f||f.read((uint8_t*)&h,sizeof h)!=sizeof h||!valid(h)||f.size()!=sizeof h+h.len||!streamApp(f,h,nullptr))return false;
 revision=h.rev;
 if(!install){show("SIGNATURE OK");return true;}
 show("WRITING APP",0);
 if(!f.seek(sizeof h)||!pref.putUChar("pending",path==localPath?1:2))return false;
 led(17);
 esp_ota_handle_t handle;
 if(esp_ota_begin(target,h.len,&handle)!=ESP_OK)return false;
 if(!streamApp(f,h,&handle)){esp_ota_abort(handle);return false;}
 if(esp_ota_end(handle)!=ESP_OK||!pref.putUInt("rev",h.rev)||!bootApp())return false;
 pref.putUChar("pending",0);return true;
}
#include "direct.h"
#include "pages.h"
void receive(){
 if(!mounted){receiveDirect();return;}
 auto& u=web.upload();
 if(u.status==UPLOAD_FILE_START){
  ready=false;received=0;transfer=mounted&&!reboot;
  if(transfer){incoming=SD.open(uploadPath,FILE_WRITE);transfer=bool(incoming);}
 }else if(u.status==UPLOAD_FILE_WRITE&&transfer){
  if(u.currentSize>limit+112-received||incoming.write(u.buf,u.currentSize)!=u.currentSize)transfer=false;
  else received+=u.currentSize;
 }else if(u.status==UPLOAD_FILE_END||u.status==UPLOAD_FILE_ABORTED){
  incoming.close();ready=transfer&&u.status==UPLOAD_FILE_END&&received==u.totalSize&&check(uploadPath,false);
  transfer=false;info=ready?String("Signature verified / REV ")+revision:"Upload failed. Check card and signed package.";
 }
}
void page(){
 idleSince=millis();
 String html=R"(<meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>SPF-I Recovery</title>
 <style>body{max-width:32em;margin:10vh auto;background:#10241b;color:#d2ed9b;padding:20px;font:16px monospace}button,input{padding:12px;margin:6px 0;background:#d2ed9b;color:#10241b;border:0;max-width:95%}form{margin:20px 0}</style>
 SPF-I &nbsp; / &nbsp; RECOVERY 19<hr><h2>)";
 html+=info+"</h2>";
 if(!reboot){
  html+=R"(<form method=post action=/online autocomplete=off><h3>Online update / 联网更新</h3>Use a trusted 2.4 GHz network. Credentials are held in RAM only. The hotspot closes during installation.<br><input name=ssid placeholder="Wi-Fi SSID" maxlength=32 required><br><input name=pw placeholder="Wi-Fi password" type=password maxlength=63 autocomplete=new-password><br><input name=key placeholder="KEY on device" type=password required autocomplete=off><br><button>Check and install / 检查并安装</button></form><hr>)";
  if(mounted)html+=R"(<form method=post action=/upload enctype=multipart/form-data><input type=file required name=file><br><button>1. Upload and verify</button></form>)";
  if(!mounted)html+=R"(<form method=post action=/upload enctype=multipart/form-data><p>No card. Writing starts as soon as the signed header is accepted. Interrupted uploads require another upload.</p><input type=file required name=file><br><button>Write signed package now</button></form>)";
  if(ready)html+="<form method=post action=/install><button>2. Install signed update</button></form>";
  html+="<form method=post action=/exit><button>Return to application</button></form>";
 }
 html+="Keep power connected. Do not remove TF card.<hr>Zhuym07 / CkarFly &middot; GPL-3.0-only &middot; github.com/Zhuym07/spf-i-cyd";
 web.sendHeader("X-Frame-Options","DENY");web.sendHeader("Cache-Control","no-store");web.send(200,"text/html",html);
}
void setup(){
 Serial.begin(115200);
 for(int p:{4,16,17,33,5,15}){pinMode(p,OUTPUT);digitalWrite(p,HIGH);}
 led(17);
 auto self=esp_ota_get_running_partition();
 target=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,"app0");
 if(!target||self->address!=0x2b0000||target->address!=0x10000||target->size!=limit||!pref.begin("spfOta",false)){led(4);while(true)delay(1000);}
 pinMode(0,INPUT_PULLUP);pinMode(BL,OUTPUT);pinMode(DC,OUTPUT);
 Preferences display;display.begin("spe1v4",true);initLCD(display);display.end();
 auto rtc=(volatile uint32_t*)0x50001ff0;
 uint32_t cause=rtc[0]==0x53504633?rtc[3]:0;
 why=cause==1?"BOOT KEY":cause==2?"STARTUP FAILED":"RECOVERY MODE";
 rtc[1]=0;rtc[2]=~0U;rtc[3]=0;
 show("CHECKING SYSTEM",0);
 // Manual boot override and corrupt APP fallback may not have selected REC in otadata.
 const auto chosen=esp_ota_get_boot_partition();if((!chosen||chosen->address!=self->address)&&esp_ota_set_boot_partition(self)!=ESP_OK){
  show("BOOT DATA ERROR",0);while(true)delay(500);
 }
 mounted=SD.begin(5,SPI,8000000,"/sd",4,false);
 bool card=pref.getBool("card",false);
 pref.putBool("card",false);
 uint8_t pending=pref.getUChar("pending",0);
 if(!mounted)info="Direct recovery / no TF card.";
 else if(!cause&&(card||pending==1||pending==2)){
  show("CHECKING UPDATE",0);
  if(check(pending==2?uploadPath:localPath,true))return;
  else if(pending==2&&check(localPath,true))return;
  info="Update failed. Upload a valid signed package.";
 }
 String pass;

 WiFi.persistent(false);WiFi.mode(WIFI_AP);
 {
  pass="";for(int i=0;i<12;i++)pass+="ABCDEFGHJKLMNPQRSTUVWXYZ23456789"[esp_random()%32];
 }
 password=pass;
 if(!WiFi.softAP("SPF-I-REC",pass.c_str(),1,false,1)){led(4);delay(5000);ESP.restart();}
 show(mounted?"TF CARD READY":"DIRECT UPLOAD");
 web.on("/",HTTP_GET,page);
 web.on("/online",HTTP_POST,webUpdate);
 web.on("/upload",HTTP_POST,page,receive);
 web.on("/install",HTTP_POST,[](){
  bool ok=!reboot&&ready&&check(uploadPath,true);ready=false;
  info=ok?"Installed. Restarting.":"Install failed. Retry.";if(!ok)led(4);page();
 });
 web.on("/exit",HTTP_POST,[](){
  if(!reboot&&!pref.getUChar("pending",0)&&bootApp())info="Restarting.";
  else info="Application unavailable. Retry update.";
  page();
 });
 web.begin();idleSince=millis();led(mounted&&!pending&&!card?17:4);
 Serial.println("REC19 serial ready");
 Serial.println(info);
}
void loop(){
 if(reboot){if(int32_t(millis()-reboot)>=0)ESP.restart();}
 else {
  if(pages())return;
  web.handleClient();
  static bool armed=false;
  if(digitalRead(0))armed=true;
  else if(armed&&!reboot){
   delay(45);
   if(!digitalRead(0)){
    armed=false;
    if(pref.getUChar("pending",0)||!bootApp())show("REPAIR REQUIRED");
   }
  }
 }
 delay(2);
}
