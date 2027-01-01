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
#include "portal.h"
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
String info;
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
 if(!Portal::local())return;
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
  transfer=false;info=ready?String("更新包校验通过，版本号 ")+revision:"上传失败，请检查 TF 卡和更新包。";
 }
}
void page(){
 if(!Portal::local()){Portal::redirect();return;}
 idleSince=millis();
 String html;
 html.reserve(5300);
 html+=R"HTML(<!doctype html><html lang="zh-CN"><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>SPF-I · 系统更新</title>
<style>
*{box-sizing:border-box}body{margin:0 auto;padding:24px 18px;background:#eef1e4;color:#182e26;max-width:480px;font:16px/1.55 system-ui,sans-serif}
header,footer{font:12px monospace;letter-spacing:1px}header{background:#173b31;color:#d6f49d;display:flex;justify-content:space-between;padding:10px 14px}
h1{font-size:25px;margin:20px 0 4px}p{font-size:14px;margin:6px 0 14px}small,footer{color:#4b6155}label{font-weight:600;display:block;margin-top:12px}
button,input{background:#fff;border:1px solid #859988;color:inherit;border-radius:5px;padding:11px;font:inherit;margin:5px 0;width:100%}
button{background:#183d31;color:#fff;border:0;font-weight:600;margin-top:15px}button:active{opacity:.8}
button.alt{background:none;color:#183d31;border:1px solid #859988}
details{margin-top:18px;padding:14px 0;border-block:1px solid #bcc8b7}summary{cursor:pointer;font-weight:600}
aside{background:#dbe9c1;padding:12px;margin:14px 0}footer{margin-top:24px;letter-spacing:0;line-height:1.65}
</style><header><b>SPF-I</b><span>SYSTEM UPDATE</span></header>)HTML";
 if(info.length())html+="<aside role=status>"+info+"</aside>";
 if(!reboot){
  if(!ready){
   html+=R"HTML(<h1>在线更新</h1><small>Online update</small>
<p>手机已连接设备。请填写能上网的 <b>2.4 GHz Wi-Fi</b>，无需再输入设备屏幕上的密码。</p>
<form method=post action=/online autocomplete=off>
<input type=hidden name=session value=")HTML";
   html+=formToken;
   html+=R"HTML("><label for=ssid>网络名称 · Wi-Fi name</label>
<input id=ssid name=ssid required maxlength=32 autocapitalize=none spellcheck=false placeholder="家庭网络或另一部手机的热点">
<label for=pw>网络密码 · Wi-Fi password</label>
<input id=pw name=pw type=password maxlength=63 autocomplete=new-password placeholder="无密码网络可留空">
<p>仅用于本次连接。开始后手机会断开设备热点，请看设备屏幕。检测到新版本后会自动安装，请保持供电。</p>
<button>检查并安装 · Check &amp; install</button></form>)HTML";
  }
  html+=ready?"<details open>":"<details>";
  html+="<summary>离线安装 · Offline update</summary>";
  if(ready)html+="<form method=post action=/install><button>确认安装 · Install</button></form>";
  else{
   html+=mounted?"<p>选择签名更新包 SPFI.UPD。校验通过后再确认安装，请勿拔出 TF 卡。</p>":"<p>未检测到 TF 卡。选择签名更新包 SPFI.UPD 后，点击下方按钮将直接开始写入。若中断请重新上传。</p>";
   html+=R"(<form method=post action=/upload enctype=multipart/form-data><input type=file required name=file aria-label="选择更新包">)";
   html+=mounted?"<button>上传并校验 · Verify</button>":"<button>上传并安装 · Install</button>";
   html+="</form>";
  }
  html+="</details><form method=post action=/exit><button class=alt>返回设备 · Exit</button></form>";
 }
 html+="<footer>Zhuym07 / CkarFly &middot; GPL-3.0-only<br>github.com/Zhuym07/spf-i-cyd</footer></html>";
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
 Preferences display;display.begin("spe1v4",true);initLCD(display);english=display.getBool("uiEn",false);display.end();
 auto rtc=(volatile uint32_t*)0x50001ff0;
 uint32_t cause=rtc[0]==0x53504633?rtc[3]:0;
 repair=cause==2;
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
 repair=repair||pending;
 if(!mounted)info="";
 else if(!cause&&(card||pending==1||pending==2)){
  show("CHECKING UPDATE",0);
  if(check(pending==2?uploadPath:localPath,true))return;
  else if(pending==2&&check(localPath,true))return;
  info="未找到可用更新包，请检查文件或改用在线更新。";
 }
 String pass;

 WiFi.persistent(false);WiFi.mode(WIFI_AP);
 {
  pass="";for(int i=0;i<12;i++)pass+="ABCDEFGHJKLMNPQRSTUVWXYZ23456789"[esp_random()%32];
 }
 password=pass;
 // The browser posts a fresh session token automatically. Never send the AP key in HTML.
 for(int i=0;i<16;i++)formToken+=String(esp_random()&255,HEX);
 if(repair&&!info.length())info="上次启动或更新未完成，请重新安装更新。";
 if(!WiFi.softAP(apName,pass.c_str(),1,false,1)){led(4);delay(5000);ESP.restart();}
 show(mounted?"TF CARD READY":"DIRECT UPLOAD");
 Portal::start();
 web.on("/",HTTP_GET,page);
 web.on("/",HTTP_HEAD,[](){
  if(!Portal::local()){Portal::redirect();return;}
  web.sendHeader("Cache-Control","no-store");web.send(200,"text/html","");
 });
 web.on("/online",HTTP_POST,webUpdate);
 web.on("/upload",HTTP_POST,page,receive);
 web.on("/install",HTTP_POST,[](){
  if(!Portal::local()){Portal::redirect();return;}
  bool ok=!reboot&&ready&&check(uploadPath,true);ready=false;
  info=ok?"安装完成，设备正在重启。":"安装失败，请重新上传。";if(!ok)led(4);page();
 });
 web.on("/exit",HTTP_POST,[](){
  if(!Portal::local()){Portal::redirect();return;}
  if(!reboot&&!pref.getUChar("pending",0)&&bootApp())info="正在返回应用，请看设备屏幕。";
  else info="当前应用无法启动，请先完成更新。";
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
  Portal::tick();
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
