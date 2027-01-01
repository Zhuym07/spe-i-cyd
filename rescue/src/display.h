#pragma once
#include "../../shared/display.h"
#include <qrcode.h>
// 5x7 columns. The recovery UI uses no assets from the application or card.
static const char letters[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-/: ";
static const uint8_t glyphs[][5]={
 {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},{24,20,18,127,16},
 {39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},
 {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},
 {127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},
 {127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},
 {127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
 {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},
 {97,81,73,69,67},{0,96,96,0,0},{8,8,8,8,8},{32,16,8,4,2},{0,54,54,0,0},{}
};
static uint8_t canvas[240][40];
static String password;
static constexpr char apName[]="SPF-I-REC";
static constexpr int qrLeft=5,qrTop=36,qrBox=148;
static bool qrReady;
static void drawJoinCode(esp_qrcode_handle_t code){
 const int n=esp_qrcode_get_size(code);
 if(n<=0||n>29)return;
 const int offset=(qrBox-4*n)/2;
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){
  if(!esp_qrcode_get_module(code,x,y))continue;
  for(int j=0;j<4;j++)for(int i=0;i<4;i++){
   int col=qrLeft+offset+4*x+i;
   canvas[qrTop+offset+4*y+j][col/8]|=1<<(col%8);
  }
 }
 qrReady=true;
}
static bool joinCode(){
 // Both the fixed SSID and the random base32 password are delimiter-free.
 char payload[64];
 int len=snprintf(payload,sizeof payload,"WIFI:T:WPA;S:%s;P:%s;;",apName,password.c_str());
 if(len<=0||len>=int(sizeof payload))return false;
 esp_qrcode_config_t cfg=ESP_QRCODE_CONFIG_DEFAULT();
 cfg.display_func=drawJoinCode;
 cfg.max_qrcode_version=3;
 cfg.qrcode_ecc_level=ESP_QRCODE_ECC_MED;
 qrReady=false;
 return esp_qrcode_generate(&cfg,payload)==ESP_OK&&qrReady;
}
#include "update_glyphs.h"
static bool english=false,repair=false;
static const char* tr(const char* cn,const char* en){return english?en:cn;}
static void dotAt(int x,int y){
 if(unsigned(x)<320&&unsigned(y)<240)canvas[y][x/8]|=1<<(x%8);
}
static void label(int x,int y,const char *s){
 while(*s){
  uint8_t ch=*s++;
  if(ch<128){
   auto p=strchr(letters,ch);
   if(p)for(int c=0;c<10;c++)for(int r=0;r<14;r++)
    if(glyphs[p-letters][c/2]&(1<<(r/2)))dotAt(x+c,y+1+r);
   x+=12;
  }else{
   if((ch&240)!=224||!s[0]||!s[1])return;
   uint16_t cp=((ch&15)<<12)|((s[0]&63)<<6)|(s[1]&63);s+=2;
   for(unsigned i=0;i<sizeof cnIds/sizeof cnIds[0];i++)if(cp==cnIds[i]){
    for(int j=0;j<256;j++)if(cnBits[i][j/8]&(128>>(j%8)))dotAt(x+j%16,y+j/16);
    break;
   }
   x+=16;
  }
 }
}
enum Symbol {Camera,Wireless,Browser,Power};
static void icon(int x,int y,Symbol kind){
 static constexpr uint16_t rows[][12]={
  {0x0f0,0x198,0xfff,0x801,0x8f1,0x909,0x909,0x909,0x8f1,0x801,0xfff,0},
  {0,0x1f8,0x606,0x801,0x0f0,0x30c,0x402,0x0f0,0x108,0,0x060,0x060},
  {0xfff,0x801,0xab1,0x801,0xfff,0x801,0x801,0x801,0x801,0x801,0xfff,0},
  {0x108,0x108,0x108,0x7fe,0x402,0x402,0x402,0x204,0x1f8,0x060,0x060,0x060}
 };
 for(int j=0;j<12;j++)for(int i=0;i<12;i++)if(rows[kind][j]&(2048>>i))
  for(int k=0;k<4;k++)dotAt(x+2*i+k%2,y+2*j+k/2);
}
static const char* statusText(const char *msg){
 if(english)return msg;
 static const char* const pairs[][2]={
  {"CONNECTING","正在连接无线网络"},{"SYNC CLOCK","正在同步时间"},
  {"MIRROR","正在尝试备用站"},{"CHECKING HTTPS","正在检查新版本"},{"CHECKING SYSTEM","正在准备更新"},
  {"WRITING APP","正在安装更新"},{"SIGNATURE OK","更新包校验通过"},
  {"BOOT DATA ERROR","启动异常，请用数据线修复"},{"CHECKING UPDATE","正在检查更新包"},
  {"RESTARTING","正在重新启动"},{"UP TO DATE","已是最新版本"},
  {"UPDATE FAILED","更新未完成，稍后请重新扫码"},{"UPLOAD AGAIN","请重新上传完整的更新包"},
  {"REPAIR REQUIRED","请先完成系统修复"},{"WIFI FAILED","连接失败，请检查网络和密码"}
 };
 for(auto &p:pairs)if(!strcmp(msg,p[0]))return p[1];
 return msg;
}
static void show(const char *msg,int pct=-1){
 memset(canvas,0,sizeof canvas);
 label(10,8,"SPF-I");
 label(102,8,repair?tr("系统修复","SYSTEM REPAIR"):tr("系统更新","SYSTEM UPDATE"));
 const bool entry=password.length()&&pct<0&&
   (!strcmp(msg,"TF CARD READY")||!strcmp(msg,"DIRECT UPLOAD"));
 const bool join=entry&&joinCode();
 if(join){
  icon(161,46,Camera);
  label(193,49,tr("用相机扫码","SCAN QR"));
  label(194,76,tr("或","OR"));
  icon(161,102,Wireless);
  label(193,104,tr("手动连接","JOIN WI-FI"));
  label(162,130,apName);
  label(162,154,password.c_str());
 }else if(password.length()&&pct<0){
  label(12,50,entry?tr("请手动连接无线网络","JOIN WI-FI"):statusText(msg));
  icon(14,83,Wireless);label(52,87,apName);
  label(15,127,tr("密码","KEY"));label(71,127,password.c_str());
 }else{
  label(18,85,statusText(msg));
  if(pct>=0&&(!strcmp(msg,"WRITING APP")||pct==100)){
   char num[8];snprintf(num,sizeof num,"%d/100",pct);label(18,126,num);
  }
 }
 if(password.length()&&pct<0){
  icon(12,184,Browser);label(45,186,"HTTP://192.168.4.1");
  label(12,216,repair?tr("请连接设备并完成修复","CONNECT TO REPAIR"):tr("按 BOOT 返回应用","BOOT / EXIT"));
 }else{
  icon(12,206,Power);label(48,210,tr("请保持供电","KEEP POWER CONNECTED"));
 }
 lcd.beginTransaction(SPISettings(20000000,MSBFIRST,SPI_MODE0));
 digitalWrite(CS,LOW);window(320,240);
 static uint16_t row[320];
 for(int j=0;j<240;j++){
  int y=reverseRows?239-j:j;
  for(int x=0;x<320;x++){
   bool ink=(canvas[y][x/8]>>(x%8))&1;
   if(y<32||(y>=189&&y<196&&x>=12&&x<12+296*pct/100))ink=!ink;
   bool inCode=join&&x>=qrLeft&&x<qrLeft+qrBox&&y>=qrTop&&y<qrTop+qrBox;
   row[x]=__builtin_bswap16(inCode?(ink?0x0000:0xffff):(ink?0x10e3:0xaf4b));
  }
  lcd.writeBytes((uint8_t*)row,sizeof row);
 }
 digitalWrite(CS,HIGH);lcd.endTransaction();backlight(true);
}
