#pragma once
#include <memory>
#include <HTTPClient.h>
#include "../../shared/device_web.h"
#include <WiFiClientSecure.h>
#include <qrcode.h>
#include <esp_sntp.h>
#include <mbedtls/sha256.h>
#include "../../rescue/src/trust.h"
namespace Navigation {void lettering(int,int,const char*,int);}
namespace NetTime {
struct Profile {
 char ssid[33],pw[64],id[33];
 uint8_t sync,share;
};
static Profile profile{},draft{};
static Preferences prefs;
static std::atomic<bool> running{false},cancel{false},synced{false};
static uint32_t due=10000,stopAt;
static bool ap=false,saved=false,confirmForget=false;
static String token;
static bool zonePanel=false,zoneAuto=true;
static int phoneZone=480,draftZone=480,chosenZone=480;
static void applyZone(){
 Desk::zone=(zoneAuto?phoneZone:chosenZone)*60;
}
static void zoneLabel(char *label){
 int z=Desk::zone/60;
 snprintf(label,12,"UTC%c%02d:%02d",z<0?'-':'+',abs(z)/60,abs(z)%60);
}
static std::unique_ptr<WebServer> web;

static char serial[16]="";
static const char* const servers[]={"ntp.aliyun.com","ntp1.aliyun.com","time.cloudflare.com"};
static void init(){
 if(prefs.begin("desknet",false)&&prefs.getBytesLength("cfg")==sizeof profile)
  prefs.getBytes("cfg",&profile,sizeof profile);
 phoneZone=prefs.getInt("phoneZone",480);
 chosenZone=prefs.getInt("chosenZone",480);
 zoneAuto=prefs.getBool("zoneAuto",true);applyZone();
 uint8_t mac[6],hash[32];
 if(esp_efuse_mac_get_default(mac)==ESP_OK&&!mbedtls_sha256_ret(mac,6,hash,0))
  snprintf(serial,sizeof serial,"LC-%02X%02X%02X%02X",hash[0],hash[1],hash[2],hash[3]);
}
static bool save(const Profile &p){
 if(prefs.putBytes("cfg",&p,sizeof p)!=sizeof p)return false;
 profile=p;due=millis();nextDraw=0;return true;
}
static void randomId(char *out){
 for(int i=0;i<4;i++)snprintf(out+8*i,9,"%08X",unsigned(esp_random()));
}
static bool validTime(time_t t){return t>1700000000&&t<2147483647;}
static bool live(uint32_t end){return !cancel&&int32_t(end-millis())>0;}
static bool ntp(uint32_t end){
 for(auto host:servers){
  if(!live(end)||WiFi.status()!=WL_CONNECTED)break;
  configTime(0,0,host);
  bool ok=false;
  for(int i=0;i<25&&live(end);i++){
   if(sntp_get_sync_status()==SNTP_SYNC_STATUS_COMPLETED&&validTime(time(nullptr))){ok=true;break;}
   delay(100);
  }
  sntp_stop();
  if(ok)return true;
 }
 return false;
}
static void report(uint32_t end){
 if(!live(end)||WiFi.status()!=WL_CONNECTED||ESP.getMaxAllocHeap()<22000)return;
 WiFiClientSecure tls;tls.setCACert(roots);tls.setHandshakeTimeout(3);
 HTTPClient http;http.setConnectTimeout(2200);http.setTimeout(2400);
 if(!http.begin(tls,"https://spf-i.zer0code.cn/api/device/activate"))return;
  char body[136];
  snprintf(body,sizeof body,"{\"id\":\"%s\",\"version\":\"%s\",\"panel\":%u}",profile.id,About::version,unsigned(preset));
  http.addHeader("Content-Type","application/json");
 if(live(end))http.POST(String(body));
 http.end();
}
static void worker(void*){
 uint32_t end=millis()+20000;
 bool ok=false;
 WiFi.persistent(false);
 if(WiFi.mode(WIFI_STA)){
  WiFi.setAutoReconnect(false);
  WiFi.begin(profile.ssid,profile.pw);
  for(int i=0;i<80&&live(end)&&WiFi.status()!=WL_CONNECTED;i++)delay(100);
  if(live(end)&&WiFi.status()==WL_CONNECTED){
   ok=ntp(end);
   if(ok&&profile.share&&profile.id[0]&&live(end)){
    uint32_t day=(time(nullptr)+28800)/86400;
    // Reserve before sending. Never retry an ambiguous POST in the same day.
    if(prefs.getUInt("sent",0)<day&&prefs.putUInt("sent",day)==4)
     report(end);
   }
  }
 }
 WiFi.disconnect(true,false);WiFi.mode(WIFI_OFF);
 if(ok)synced=true;
 due=millis()+(ok?43200000UL:cancel?60000UL:900000UL);
 running=false;vTaskDelete(nullptr);
}
static void close(){
 if(ap){Join::stop();web->stop();web.reset();WiFi.softAPdisconnect(true);WiFi.mode(WIFI_OFF);}
 draft=Profile{};token="";ap=saved=confirmForget=false;
}
static void page(const String &html){
 web->sendHeader("Cache-Control","no-store");
 web->sendHeader("Content-Security-Policy",String("default-src 'none'; style-src 'unsafe-inline'; script-src 'nonce-")+token+"'; form-action 'self'; frame-ancestors 'none'; base-uri 'none'");
 web->sendHeader("Referrer-Policy","no-referrer");
 web->send(200,"text/html; charset=utf-8",String(DeviceWeb::head)+"网络与时间</header>"+html);
}
static bool local(){
 return !saved&&ap&&(web->hostHeader()=="192.168.4.1"||web->hostHeader()=="192.168.4.1:80");
}
static void start(){
 if(!Join::begin('T'))return;
 if(!web){
  web.reset(new(std::nothrow) WebServer(80)); if(!web){WiFi.softAPdisconnect(true);WiFi.mode(WIFI_OFF);return;}
  web->on("/",HTTP_GET,[](){
   if(!local()){Join::redirect(*web);return;}
   page(String(F("<h1>连接 Wi-Fi</h1><p>请选择 2.4 GHz 网络。保存后会自动校时，并读取手机当前的时区偏移。</p><form method=post action=/save><input type=hidden id=tz name=tz><script nonce='"))+token+F("'>document.getElementById('tz').value=-new Date().getTimezoneOffset()</script><input type=hidden name=token value='")+token+
    F("'><label>网络名称<input autocapitalize=none spellcheck=false name=ssid required maxlength=32></label><label>密码<input type=password name=pw maxlength=63 autocomplete=off></label><p>保存后自动校时。网络名称和密码仅存本机。</p><label><input type=checkbox name=ask checked> 帮助我们改进设备</label><p>可选。每天最多发送一次独立随机编号、固件版本、屏幕预设，用于统计活跃设备和兼容性。不会发送原始 MAC、机身序列号或个人文件。仅校时同样可用。</p><a href=/privacy target=_blank>隐私说明</a><p><button>继续</button></p></form>"));
  });
  web->on("/privacy",HTTP_GET,[](){page(F("CkarFly 提供此功能。使用 Cloudflare D1 保存最近 90 天的活跃记录，统计编号可关联多日。可在设备网络设置中关闭统计或忘记网络。网络服务商可能处理连接 IP。联网后可查看 <a href='https://spf-i.zer0code.cn/privacy'>完整隐私政策及联系方式</a>。"));});
  web->on("/save",HTTP_POST,[](){
   if(!local()||web->arg("token")!=token){web->send(403);return;}

   if(web->hasArg("ssid")){
    auto s=web->arg("ssid"),p=web->arg("pw");
    if(!s.length()||s.length()>32||p.length()>63||(p.length()&&p.length()<8)){
     page("请返回检查网络名（1–32 字节）和密码（8–63 字节或留空）。");return;
    }
    String zone=web->arg("tz");int minutes=zone.toInt();
    draftZone=(zone==String(minutes)&&minutes>=-720&&minutes<=840)?minutes:phoneZone;
    draft=Profile{};s.toCharArray(draft.ssid,sizeof draft.ssid);p.toCharArray(draft.pw,sizeof draft.pw);
    draft.sync=1;
    if(web->hasArg("ask")){
     page(String(F("<h1>愿意帮我改进 SPF-I 吗？</h1><p>知道这台小机器还在被使用，会鼓励我继续创作。你的参与也能帮我决定优先适配哪些屏幕。</p><aside>每天最多发送一次随机设备编号、固件版本和屏幕预设。编号可关联多日记录，按 90 天窗口统计。</aside><p>不上传 Wi-Fi 密码、原始 MAC、机身序列号、阅读内容或画作。可随时在设备上关闭。仅校时也能使用全部功能。</p><a href=/privacy target=_blank>查看隐私说明</a><form class=choice method=post action=/save><input type=hidden name=token value='"))+token+
      F("'><button class=quiet name=choice value=no>仅校时</button><button class=accept name=choice value=yes>参与统计</button></form>"));return;
    }
   }else{
    if(!draft.sync||(web->arg("choice")!="yes"&&web->arg("choice")!="no")){web->send(400);return;}
    draft.share=web->arg("choice")=="yes";
    if(draft.share){
     if(profile.share)memcpy(draft.id,profile.id,sizeof draft.id);
     else randomId(draft.id);
    }
   }
   if(!save(draft)){page("保存失败，请重试。");return;}
   phoneZone=draftZone;prefs.putInt("phoneZone",phoneZone);applyZone();
   draft=Profile{};page("已保存。热点即将关闭，设备会在待机时自动校时。");saved=true;stopAt=millis()+1300;
  });
 }
 char nonce[33];randomId(nonce);token=nonce;
 ap=true;stopAt=millis()+300000;Join::portal(*web);web->begin();
}
static void tick(){
 if(ap){
  if(screen!=NET_MENU||int32_t(millis()-stopAt)>=0){
   bool done=saved;close();if(done&&screen==NET_MENU)idleStart();
  }else {Join::tick();web->handleClient();}
  return;
 }
 if(running){if(screen!=IDLE)cancel=true;return;}
 if(screen!=CLOCK_SET&&synced.exchange(false)){Desk::manual=false;nextDraw=0;}
 if(screen!=IDLE||Link20::on||Notify::st||!profile.sync||btStarted()||D1::exclusive()||D1::ap||int32_t(millis()-due)<0||
    millis()-uiTime<1000||ESP.getFreeHeap()<85000||ESP.getMaxAllocHeap()<22000)return;
 cancel=false;running=true;
 if(xTaskCreatePinnedToCore(worker,"desk-sync",8192,nullptr,1,nullptr,0)!=pdPASS){
  running=false;due=millis()+60000;
 }
}
static void back(){
 if(ap||confirmForget){close();nextDraw=0;return;}
 if(zonePanel){zonePanel=false;nextDraw=0;return;}
 enter(OPTIONS);
}
static void row(int y,const char* name,bool on){
 Navigation::lettering(17,y+8,name,1);
 rect(252,y+8,48,23);rect(254,y+10,44,19,on?1:0);
 rect(on?278:256,y+12,18,15,on?0:1);
}
static void draw(){
 memset(pixels,0,sizeof pixels);
 if(ap){joinScreen(uiText("手机配网","Wi-Fi setup"));return;}
 char zone[12];zoneLabel(zone);
 Shelf::title(uiText("网络与时间","Network & time"),zone);
 if(running){Shelf::text(15,90,uiText("正在断开网络","Disconnecting"));return;}
 if(zonePanel){
  row(36,uiText("跟随手机","Phone zone"),zoneAuto);
  Shelf::btn(12,80,64,46,"-");Shelf::btn(244,80,64,46,"+");
  Navigation::lettering(100,91,zone,1);
  Shelf::text(16,133,uiText("配网时读取手机时区","Phone offset at Wi-Fi setup"));
  if(!profile.sync){rect(12,158,296,42);Navigation::lettering(30,167,uiText("手动校时","Set clock"),0);}
  else Shelf::text(16,172,uiText("关闭自动校时后可手动设置","Turn auto time off to set clock"));
  return;
 }
 rect(12,39,296,44);
 Navigation::lettering(26,49,profile.ssid[0]?uiText("更换无线网络","Change Wi-Fi"):uiText("连接无线网络","Connect Wi-Fi"),0);
 for(int i=0;i<8;i++){rect(278+i,53+i,3,3,0);rect(278+i,67-i,3,3,0);}
 row(85,uiText("自动校时","Auto time"),profile.sync);
 row(124,uiText("参与统计","Statistics"),profile.share);
 rect(13,163,294,1);
 Shelf::text(17,177,uiText("时区与手动校时","Time settings"));
 if(profile.ssid[0])Shelf::text(181,177,confirmForget?uiText("确认删除？","Confirm?"):uiText("忘记网络","Forget Wi-Fi"));
 Shelf::text(12,215,btStarted()?uiText("重启后可配网","Restart for Wi-Fi"):profile.ssid[0]?uiText("已保存网络","Network saved"):uiText("未配置","Not set"),219);
}
static void tap(int x,int y){
 if(running||ap||y<35||y>=205)return;
 nextDraw=0;
 if(zonePanel){
  if(y<77){
   chosenZone=Desk::zone/60;zoneAuto=!zoneAuto;
  }else if(y<130&&(x<82||x>237)){
   chosenZone=Desk::zone/60+(x<82?-15:15);zoneAuto=false;
   if(chosenZone>840)chosenZone=-720;
   if(chosenZone< -720)chosenZone=840;
  }else{
   if(y>=155&&!profile.sync){Desk::adjust();}
   return;
  }
  prefs.putBool("zoneAuto",zoneAuto);prefs.putInt("chosenZone",chosenZone);applyZone();return;
 }
 if(y>=164&&x>=170&&profile.ssid[0]){
  if(!confirmForget){confirmForget=true;return;}
  if(save(Profile{}))confirmForget=false;
  return;
 }
 confirmForget=false;
 Profile p=profile;
 if(y>=164){zonePanel=true;return;}
 if(y>=124&&p.share){p.share=0;memset(p.id,0,sizeof p.id);save(p);return;}
 if(y>=85&&y<124&&p.ssid[0]){p.sync=!p.sync;save(p);return;}
 if(LinkSwitch::request(LinkSwitch::Wifi))return;
 if(!btStarted()&&!D1::exclusive())start();
}
}
