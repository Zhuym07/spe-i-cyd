// SPF-I Link / Android + iOS lab. GPL-3.0-only
#pragma once
#include <esp_gap_ble_api.h>
#include <esp_gattc_api.h>
#include "ancs_frame.h"
namespace Notify {
struct Card {char body[97];char title[49];uint8_t app;char stamp[6];uint32_t at;bool fresh;};
struct State {
 QueueHandle_t queue;
 Card inbox[8],rx;
 int n,index,used;
 uint8_t owner[6],ask[6];
 volatile bool closing,server,expired,stopped;
 volatile bool known,confirm,save,ready,failed;
 volatile uint32_t channel;
 uint32_t code,start; volatile uint32_t until; bool unread;
 bool popup,ios,banners,sound,details;
};
static State* st;
#include "iphone.h"
#include "banner.h"
#include "alert_list.h"
void rememberMode(uint8_t mode){
 if(settings.getUChar("linkBoot",0)!=mode&&settings.putUChar("linkBoot",mode)!=1)
  Serial.println("LINK setting save failed");
}
void discover(State &a){
 a.expired=false;a.ready=false;a.start=millis();a.until=0;
 auto err=esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE,a.known?ESP_BT_NON_DISCOVERABLE:ESP_BT_GENERAL_DISCOVERABLE);
 a.failed=err!=ESP_OK;a.ready=!a.failed;
 Serial.printf("LINK discover=%d err=%d heap=%u\n",!a.known,int(err),ESP.getFreeHeap());
}
void gap(esp_bt_gap_cb_event_t e,esp_bt_gap_cb_param_t* p){
 if(!st||st->closing)return;
 auto &a=*st;
 if(e==ESP_BT_GAP_CONFIG_EIR_DATA_EVT&&a.server){
  Serial.printf("LINK EIR=%d\n",int(p->config_eir_data.stat));
  if(p->config_eir_data.stat==ESP_BT_STATUS_SUCCESS)discover(a);else a.failed=true;
 }
 if(e==ESP_BT_GAP_CFM_REQ_EVT){
  if(!a.ready||a.known||a.confirm||millis()-a.start>120000){
   esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda,false);return;
  }
  memcpy(a.ask,p->cfm_req.bda,6);a.code=p->cfm_req.num_val;a.confirm=true;
 }
 if(e==ESP_BT_GAP_PIN_REQ_EVT){esp_bt_pin_code_t empty={};esp_bt_gap_pin_reply(p->pin_req.bda,false,0,empty);}
 if(e==ESP_BT_GAP_AUTH_CMPL_EVT){
  a.confirm=false;
  if(!a.known&&p->auth_cmpl.stat==ESP_BT_STATUS_SUCCESS&&!memcmp(a.ask,p->auth_cmpl.bda,6)&&a.until){
   memcpy(a.owner,a.ask,6);a.known=true;a.save=true;
  }
  a.until=0;
 }
}
void spp(esp_spp_cb_event_t e,esp_spp_cb_param_t* p){
 if(!st)return;
 auto &a=*st;
 if(e==ESP_SPP_UNINIT_EVT){a.stopped=true;return;}
 if(a.closing)return;
 if(e==ESP_SPP_INIT_EVT){
  if(p->init.status!=ESP_SPP_SUCCESS || esp_spp_start_srv(ESP_SPP_SEC_AUTHENTICATE|ESP_SPP_SEC_ENCRYPT,ESP_SPP_ROLE_SLAVE,0,Identity::link))a.failed=true;
 }
 if(e==ESP_SPP_START_EVT){
  if(p->start.status!=ESP_SPP_SUCCESS){a.failed=true;return;}
  a.server=true;
  esp_bt_cod_t cod={};cod.major=ESP_BT_COD_MAJOR_DEV_WEARABLE;cod.minor=1;
  esp_bt_eir_data_t eir={};eir.include_uuid=true;
  if(esp_bt_dev_set_device_name(Identity::link)||esp_bt_gap_set_cod(cod,ESP_BT_SET_COD_MAJOR_MINOR)||esp_bt_gap_config_eir_data(&eir))a.failed=true;
 }
 if(e==ESP_SPP_SRV_OPEN_EVT){
  if(a.channel||!a.known||memcmp(a.owner,p->srv_open.rem_bda,6)){
   esp_spp_disconnect(p->srv_open.handle);return;
  }
  a.used=0;a.channel=p->srv_open.handle;
  static const char hello[]="SPFI-LINK/1\n";
  esp_spp_write(a.channel,sizeof(hello)-1,(uint8_t*)hello);
 }
 if(e==ESP_SPP_CLOSE_EVT&&p->close.handle==a.channel)a.channel=0;
 if(e==ESP_SPP_DATA_IND_EVT&&a.channel&&p->data_ind.handle==a.channel){
  for(int i=0;i<p->data_ind.len;i++){
   auto ch=p->data_ind.data[i];
   if(ch=='\n'){
    if(a.used>0&&a.used<=96){a.rx.body[a.used]=0;xQueueSend(a.queue,&a.rx,0);}
    a.used=0;
   }else if(ch==0||a.used>=96)a.used=97;
   else a.rx.body[a.used++]=ch;
  }
 }
}
void start(bool ios){
 if(st||btStarted()||D1::ap)return;
 st=new(std::nothrow) State{};
 if(!st)return;
 auto &a=*st;
 Serial.printf("LINK mode=%s heap=%u\n",ios?"ANCS":"SPP",ESP.getFreeHeap());a.start=millis();a.queue=xQueueCreate(4,sizeof(Card));
 a.banners=settings.getBool("ntBanner",true);a.sound=settings.getBool("ntSound",true);
 a.details=!ios&&settings.getBool("ntBody",false);
 a.ios=ios;if(ios){if(settings.getBytesLength("iosMAC")==6)a.known=settings.getBytes("iosMAC",a.owner,6)==6;if(!a.queue||!IOS::start())a.failed=true;return;}
 if(settings.getBytesLength("notifyMAC")==6)a.known=settings.getBytes("notifyMAC",a.owner,6)==6;
 esp_bt_controller_config_t cfg=BT_CONTROLLER_INIT_CONFIG_DEFAULT();cfg.mode=ESP_BT_MODE_CLASSIC_BT;
 esp_bt_io_cap_t cap=ESP_BT_IO_CAP_IO;
 if(!a.queue||
 esp_bt_controller_init(&cfg)||esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT)||
 esp_bluedroid_init()||esp_bluedroid_enable()||
 esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE,&cap,sizeof cap)||
 esp_bt_gap_register_callback(gap)||esp_spp_register_callback(spp)||esp_spp_init(ESP_SPP_MODE_CB))a.failed=true;
}
void resumeLink(){
 uint8_t mode=settings.getUChar("linkBoot",0);
 if((mode==1||mode==2)&&settings.getBytesLength(mode==1?"notifyMAC":"iosMAC")==6){
  Serial.println("LINK auto start");
  start(mode==2);
 }
}
void shutdownLink(){
 rememberMode(0);returnTo=OPTIONS;
 if(!st)return;
 auto &a=*st;a.closing=true;a.confirm=false;a.popup=false;
 if(esp_bluedroid_get_status()==ESP_BLUEDROID_STATUS_ENABLED){
  if(a.ios){
   esp_ble_gap_stop_advertising();
   if(IOS::cl&&IOS::cl->connected)esp_ble_gap_disconnect(IOS::cl->peer);
   delay(180);
  }else{
   esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE,ESP_BT_NON_DISCOVERABLE);
   if(a.server&&esp_spp_deinit()==ESP_OK){
    for(int i=0;i<150&&!a.stopped;i++)delay(10);
   }
  }
  esp_bluedroid_disable();
 }
 if(esp_bluedroid_get_status()==ESP_BLUEDROID_STATUS_INITIALIZED)esp_bluedroid_deinit();
 if(esp_bt_controller_get_status()==ESP_BT_CONTROLLER_STATUS_ENABLED)esp_bt_controller_disable();
 if(esp_bt_controller_get_status()==ESP_BT_CONTROLLER_STATUS_INITED)esp_bt_controller_deinit();
 if(esp_bluedroid_get_status()!=ESP_BLUEDROID_STATUS_UNINITIALIZED||esp_bt_controller_get_status()!=ESP_BT_CONTROLLER_STATUS_IDLE){
  a.failed=true;return;
 }
 if(a.queue)vQueueDelete(a.queue);
 delete IOS::cl;IOS::cl=nullptr;
 delete st;st=nullptr;
 Serial.printf("LINK off heap=%u\n",ESP.getFreeHeap());
 enter(OPTIONS);
}
void tick(){
 if(!st)return;
 auto &a=*st;
 if(a.closing)return;
 if(!a.ios&&!a.ready&&!a.expired&&millis()-a.start>10000)a.failed=true;
 if(a.save&&a.ios){a.save=false;if(settings.putBytes("iosMAC",a.owner,6)==6)rememberMode(2);}
 if(a.save&&!a.ios){a.save=false;if(settings.putBytes("notifyMAC",a.owner,6)==6)rememberMode(1);
 esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE,ESP_BT_NON_DISCOVERABLE);}
 if(a.ios)IOS::tick();
 static uint32_t lastLink=~0u;uint32_t state=(a.channel?1:0)|(a.failed?2:0)|(a.confirm?4:0)|(a.known?8:0);if(state!=lastLink){lastLink=state;Serial.printf("LINK status=%u heap=%u min=%u\n",state,ESP.getFreeHeap(),ESP.getMinFreeHeap());}
 if(!a.ios&&!a.known&&a.ready&&millis()-a.start>120000){
  a.ready=false;a.expired=true;a.confirm=false;a.until=0;esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE,ESP_BT_NON_DISCOVERABLE);
 }
 if(a.confirm&&(surface()||screen==ALERTS)){returnTo=screen;enter(NOTIFY);}
 if(a.popup&&!visible()){a.popup=false;nextDraw=0;}
 Card c;
 if(a.queue&&xQueueReceive(a.queue,&c,0)&&(Link20::textOK(c.body)||(c.app&&!c.body[0]))){
  prepare(c);
  if(screen==ALERTS&&detail&&a.n){
   if(a.index==7){detail=false;page=2;}else{a.index++;page=a.index/3;}
  }else a.index=0;
  memmove(a.inbox+1,a.inbox,sizeof(Card)*7);a.inbox[0]=c;a.n=min(8,a.n+1);
  if(surface()&&a.banners){
   bool extend=visible()&&millis()-shownAt>=320&&millis()-shownAt<duration-240;
   shownAt=millis()-(extend?320:0);a.popup=true;
   Serial.println("LINK banner");
  }
  if(surface()||screen==ALERTS||screen==NOTIFY){nextDraw=0;if(a.sound)cue(38400);}
 }
}
void draw(){
 using Shelf::text;using Shelf::btn;
 memset(pixels,0,sizeof pixels);
 Shelf::title(uiText("手机通知","Notifications"),st&&st->known?String("AUTO ")+Identity::suffix:String(Identity::suffix));
 if(!st&&!btStarted()&&!D1::ap){
  text(12,55,uiText("选择手机，配对后自动连接","Auto-connect after pairing"));
  btn(12,91,142,52,"Android");btn(165,91,142,52,"iPhone");
  text(12,172,uiText("关闭可取消自动连接","Off disables auto-connect"));
 }else if(!st||st->failed){
  text(12,66,uiText("蓝牙启动失败","Bluetooth unavailable"));
  btn(12,152,294,42,st&&!st->closing?uiText("关闭","Off"):uiText("重启","Restart"));
 }else if(st->confirm){
  char b[24];snprintf(b,sizeof b,"PIN   %06u",unsigned(st->code));
  text(12,55,uiText("核对手机上的配对码","Check phone code"));text(12,94,b);
  btn(12,152,143,42,uiText("拒绝","Reject"));btn(165,152,143,42,uiText("确认","Confirm"));
 }else{
  auto &a=*st;
  if(forgetAsk){
   text(14,66,uiText("解除当前手机配对？","Forget this phone?"));
   if(a.ios)text(14,97,uiText("解除后设备将自动重启","Device restarts after unpairing"),310,2);
   btn(12,147,140,46,uiText("取消","Cancel"));btn(164,147,144,46,a.ios?uiText("解除并重启","Forget & restart"):uiText("确认","Confirm"));
  }else if(!a.known){
   text(12,49,a.ios?(const char*)IOS::cl->label:a.expired?"TIMEOUT":!a.ready?"STARTING":Identity::pair);
   text(12,82,uiText("请在手机上确认配对","Confirm pairing on phone"));
   if(!a.ios&&a.server){
    const auto mac=esp_bt_dev_get_address();char id[32];
    if(mac){snprintf(id,sizeof id,"BT  %02X:%02X    %lus",mac[4],mac[5],(unsigned long)(a.ready?120-min(120u,uint32_t(millis()-a.start)/1000):0));text(12,115,id);}
    btn(12,162,140,35,uiText("重试","Retry"));
   }
   btn(165,162,142,35,uiText("关闭","Off"));
  }else{
   text(14,39,a.ios?"iPhone":"Android");
   text(140,39,a.channel?uiText("已连接","Connected"):a.ios?(const char*)IOS::cl->label:uiText("等待连接","Waiting"),310,2);
   option(62,uiText("横幅提醒","Banners"),a.banners);
   option(96,uiText("通知提示音","Alert sound"),a.sound);
   option(130,uiText("显示正文","Show text"),a.ios?IOS::cl->details:a.details);
   btn(12,169,143,32,uiText("关闭服务","Turn off"));
   btn(165,169,142,32,uiText("解除配对","Forget"));
  }
 }
 backKey();
}
void tap(int x,int y){
 nextDraw=0;
 if(!st&&!btStarted()&&!D1::ap){if(y>=91&&y<=143){start(x>=160);if(st&&st->known&&!st->failed)rememberMode(st->ios?2:1);}return;}
 if(!st||st->failed){if(y>=152&&y<=194){if(st&&!st->closing)shutdownLink();else Reboot::ask(Reboot::Recovery);}return;}
 auto &a=*st;a.popup=false;
 if(a.confirm){
  if(y<152||y>194)return;
  a.until=x>=165?1:0;a.confirm=false;if(a.ios)esp_ble_confirm_reply(a.ask,a.until!=0);else esp_bt_gap_ssp_confirm_reply(a.ask,a.until!=0);return;
 }
 if(forgetAsk){
  if(y<147||y>193)return;
  forgetAsk=false;
  if(x<164||x>308)return;
  rememberMode(0);
  if(a.ios){IOS::forget();return;}
  esp_bt_gap_remove_bond_device(a.owner);settings.remove("notifyMAC");delay(200);shutdownLink();return;
 }
 if(!a.known){
  if(y>=162&&y<197){
   if(x>=165&&x<307)shutdownLink();
   else if(x>=12&&x<152&&!a.ios&&a.server)discover(a);
  }
  return;
 }
 if(y>=62&&y<96){a.banners=!a.banners;settings.putBool("ntBanner",a.banners);}
 else if(y>=96&&y<130){a.sound=!a.sound;settings.putBool("ntSound",a.sound);}
 else if(y>=130&&y<164){
  if(a.ios){if(!a.channel)return;IOS::cl->details=!IOS::cl->details;}
  else{a.details=!a.details;settings.putBool("ntBody",a.details);}
  if(!(a.ios?IOS::cl->details:a.details)){
   memset(a.inbox,0,sizeof a.inbox);a.n=a.index=0;xQueueReset(a.queue);
  }
 }else if(y>=169&&y<201){
  if(x>=12&&x<155)shutdownLink();
  else if(x>=165&&x<307)forgetAsk=true;
 }
}
}
