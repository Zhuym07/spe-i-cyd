// SPDX-License-Identifier: GPL-3.0-only
#include <esp_mac.h>
namespace Identity {
 char link[21],printer[22],speaker[16],pair[29],suffix[5];
 void init(){
  uint8_t mac[6]={};
  ESP_ERROR_CHECK(esp_read_mac(mac,ESP_MAC_BT));
  snprintf(suffix,sizeof suffix,"%02X%02X",mac[4],mac[5]);
  snprintf(link,sizeof link,"SPF-I Link %s",suffix);
  snprintf(printer,sizeof printer,"SPF-I PRINT %s",suffix);
  snprintf(speaker,sizeof speaker,"SPF-I %s",suffix);
  snprintf(pair,sizeof pair,"PAIR   %s",link);
  Serial.printf("BT name=%s\n",link);
 }
}
void render(int);
namespace Reboot {
 enum Reason {Print,Audio,ToAudio,Recovery,Online,CardUpdate};
 static Reason reason;
 static Screen previous;
 static bool running;
 void ask(Reason r){
  previous=screen;reason=r;running=false;enter(REBOOT_UI);
 }
 void cancel(){if(!running)enter(previous);}
 void draw(){
  using Shelf::text;
  memset(pixels,0,sizeof pixels);
  Shelf::title(uiText("设备重启","Restart"),Identity::suffix);
  if(running){
   text(52,87,uiText("正在重启，请稍候","Restarting, please wait"));
   rect(52,120,216,1);
   text(52,141,uiText("请保持供电","Keep power connected"),308,2);return;
  }
  const char* msg=reason==Online?uiText("重启进入在线更新","Restart for online update"):
    reason==CardUpdate?uiText("重启进入 TF 卡更新","Restart for TF update"):
    reason==Print?uiText("退出打印终端并重启","Exit printer and restart"):
    reason==Audio?uiText("关闭音箱连接并重启","Stop audio and restart"):
    reason==ToAudio?uiText("重启并打开蓝牙音箱","Restart into BT speaker"):
    uiText("重启以恢复蓝牙","Restart to reset Bluetooth");
  text(14,55,msg);
  text(14,88,reason==Online||reason==CardUpdate?uiText("更新期间请勿断电","Do not unplug during update"):
       uiText("连接将中断，未保存内容会丢失","Links close. Unsaved data is lost."),310,2);
  Shelf::btn(12,144,140,48,uiText("取消","Cancel"));
  Shelf::btn(165,144,143,48,uiText("确认重启","Restart"));
 }
 void tap(int,int);
}
void restartNotice(){
 Reboot::running=true;enter(REBOOT_UI);render(0);delay(1250);ESP.restart();
}
