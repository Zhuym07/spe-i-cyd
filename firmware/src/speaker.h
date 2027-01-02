// GPL-3.0-only. Original SPF-I code by Zhuym07 / CkarFly. See TERMS.md for GPL 7(b), 7(c).
#pragma once
#include <esp_bt.h>
#include <esp32-hal-bt.h>
#include <esp_bt_main.h>
#include <esp_bt_device.h>
#include <esp_gap_bt_api.h>
#include <esp_a2dp_api.h>

namespace Speaker {
enum State { Off, Booting, Idle, Scanning, Waiting, Connecting, Starting, Playing, Closing, Failed };
static State state=Off;
struct Device { uint8_t addr[6]; char name[43]; };
struct Event { int code; Device dev; };
enum { Ready, Found, EndScan, Connected, Disconnected, CanStart, Streaming, Stopped, Confirm, Pin };
static QueueHandle_t events;
static Device list[12],target;
static int count=0,page=0;
static uint32_t since=0,retry=0;
static const char* note="";
std::atomic<int> request{0};
bool active(){return state==Playing;}
static void change(State s,const char* msg){
 state=s;note=msg;since=millis();nextDraw=0;
 Serial.printf("Speaker state %d heap %u\n",int(s),ESP.getFreeHeap());
}
static void send(int code,uint8_t *addr=nullptr){
 Event e={code,{}};
 if(addr)memcpy(e.dev.addr,addr,6);
 xQueueSend(events,&e,0);
}
static void gap(esp_bt_gap_cb_event_t id,esp_bt_gap_cb_param_t *p){
 if(id==ESP_BT_GAP_DISC_STATE_CHANGED_EVT && p->disc_st_chg.state==ESP_BT_GAP_DISCOVERY_STOPPED)send(EndScan);
 if(id==ESP_BT_GAP_CFM_REQ_EVT)send(Confirm,p->cfm_req.bda);
 if(id==ESP_BT_GAP_PIN_REQ_EVT)send(Pin,p->pin_req.bda);
 if(id!=ESP_BT_GAP_DISC_RES_EVT)return;
 auto &r=p->disc_res;
 Event e={Found,{}};memcpy(e.dev.addr,r.bda,6);
 uint32_t cod=0;
 for(int i=0;i<r.num_prop;i++){
  auto &v=r.prop[i];
  if(v.type==ESP_BT_GAP_DEV_PROP_COD && v.len==4)memcpy(&cod,v.val,4);
  uint8_t *name=nullptr,len=0;
  if(v.type==ESP_BT_GAP_DEV_PROP_BDNAME){name=(uint8_t*)v.val;len=v.len;}
  if(v.type==ESP_BT_GAP_DEV_PROP_EIR){
   name=esp_bt_gap_resolve_eir_data((uint8_t*)v.val,ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME,&len);
   if(!name)name=esp_bt_gap_resolve_eir_data((uint8_t*)v.val,ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME,&len);
  }
  if(name&&len)memcpy(e.dev.name,name,min(int(len),42));
 }
 if(cod && esp_bt_gap_get_cod_major_dev(cod)!=ESP_BT_COD_MAJOR_DEV_AV &&
    !(esp_bt_gap_get_cod_srvc(cod)&ESP_BT_COD_SRVC_RENDERING))return;
 xQueueSend(events,&e,0);
}
static void profile(esp_a2d_cb_event_t id,esp_a2d_cb_param_t *p){
 if(id==ESP_A2D_PROF_STATE_EVT && p->a2d_prof_stat.init_state==ESP_A2D_INIT_SUCCESS)send(Ready);
 if(id==ESP_A2D_CONNECTION_STATE_EVT){
  auto &c=p->conn_stat;
  if(c.state==ESP_A2D_CONNECTION_STATE_CONNECTED)send(Connected,c.remote_bda);
  if(c.state==ESP_A2D_CONNECTION_STATE_DISCONNECTED)send(Disconnected,c.remote_bda);
 }
 if(id==ESP_A2D_MEDIA_CTRL_ACK_EVT && p->media_ctrl_stat.cmd==ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY &&
    p->media_ctrl_stat.status==ESP_A2D_MEDIA_CTRL_ACK_SUCCESS)send(CanStart);
 if(id==ESP_A2D_AUDIO_STATE_EVT)
  send(p->audio_stat.state==ESP_A2D_AUDIO_STATE_STARTED?Streaming:Stopped);
}
// 16 kHz signed mono -> 44.1 kHz stereo. Only the stack's pull callback owns phase.
static int32_t audio(uint8_t *buf,int32_t len){
 static int pos=0,limit=0,phase=0;
 if(!buf||len<=0)return 0;
 int n=request.exchange(0);
 if(n){pos=phase=0;limit=n==128?0:n;}
 memset(buf,0,len);
 for(int i=0;i+4<=len && pos<limit && !photoMode;i+=4){
  int k=pos+(limit==4096?6400:0);
  int16_t sample=(Cues::sample(k)*(441-phase)+Cues::sample(k+1)*phase)*256/441;
  memcpy(buf+i,&sample,2);memcpy(buf+i+2,&sample,2);
  phase+=160;if(phase>=441){phase-=441;pos++;}
 }
 return len;
}
static bool init(){
 // Force the Arduino BT translation unit into the link before initArduino releases memory.
 if(btStarted())return false;
 events=xQueueCreate(18,sizeof(Event));
 if(!events)return false;
 esp_bt_controller_config_t cfg=BT_CONTROLLER_INIT_CONFIG_DEFAULT();
 cfg.mode=ESP_BT_MODE_CLASSIC_BT;
 if(esp_bt_controller_mem_release(ESP_BT_MODE_BLE)!=ESP_OK ||
    esp_bt_controller_init(&cfg)!=ESP_OK || esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT)!=ESP_OK ||
    esp_bluedroid_init()!=ESP_OK || esp_bluedroid_enable()!=ESP_OK)return false;
 esp_bt_io_cap_t cap=ESP_BT_IO_CAP_NONE;
 esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE,&cap,sizeof cap);
 esp_bt_dev_set_device_name(Identity::speaker);
 return esp_bt_gap_register_callback(gap)==ESP_OK &&
   esp_a2d_register_callback(profile)==ESP_OK &&
   esp_a2d_source_register_data_callback(audio)==ESP_OK &&
   esp_a2d_source_init()==ESP_OK;
}
static void scan(){
 count=page=0;
 if(esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY,7,0)==ESP_OK)change(Scanning,uiText("搜索中，点击音箱连接","Scanning. Tap a speaker."));
 else change(Idle,uiText("未能搜索，请重试","Scan failed. Retry."));
}
static void connect(){
 if(esp_a2d_source_connect(target.addr)==ESP_OK)change(Connecting,uiText("正在连接","Connecting"));
 else change(Idle,uiText("连接失败，请重试","Connect failed. Retry."));
}
static void close(){
 request=128;
 esp_a2d_source_disconnect(target.addr);change(Closing,uiText("正在断开","Disconnecting"));
}
static void tick(){
 if(!events)return;
 Event e;
 while(xQueueReceive(events,&e,0)){
  bool same=!memcmp(target.addr,e.dev.addr,6);
  switch(e.code){
   case Ready:if(state==Booting)scan();break;
   case Confirm:esp_bt_gap_ssp_confirm_reply(e.dev.addr,same&&state==Connecting);break;
   case Pin:{esp_bt_pin_code_t pin={'0','0','0','0'};esp_bt_gap_pin_reply(e.dev.addr,same&&state==Connecting,4,pin);break;}
   case Found:if(state==Scanning){
    int i=0;while(i<count&&memcmp(list[i].addr,e.dev.addr,6))i++;
    if(i<12){if(i==count){list[count++]=e.dev;}else if(e.dev.name[0])list[i]=e.dev;}
   }break;
   case EndScan:if(state==Waiting)connect();else if(state==Scanning)change(Idle,count?uiText("请选择音箱","Select speaker"):uiText("请开启配对模式","Enable pairing mode"));break;
   case Connected:if(same&&state==Connecting){retry=0;change(Starting,uiText("正在启动音频","Starting audio"));}
    else esp_a2d_source_disconnect(e.dev.addr);break;
   case Disconnected:if(same && state>=Connecting && state<=Closing){
    request=128;change(Idle,uiText("已回到本机","Local audio"));
   }break;
   case CanStart:if(state==Starting)esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);break;
   case Streaming:if(state==Starting){change(Playing,uiText("已连接","Connected"));if(screen==BT_MENU)cue(4096);}break;
   case Stopped:if(state==Playing)change(Starting,uiText("恢复音频中","Resuming audio"));break;
  }
 }
 uint32_t now=millis(),age=now-since;
 if(state==Starting&&int32_t(now-retry)>=0){retry=now+900;esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);}
 if((state==Starting||state==Connecting)&&age>18000)close();
 if((state==Waiting||state==Closing||state==Booting||state==Scanning)&&age>18000)change(Failed,uiText("请重启后重试","Restart and retry"));
}
static bool busy(){return state>=Waiting&&state<=Closing;}
static void draw(){
 using Shelf::text;using Shelf::btn;
 memset(pixels,0,sizeof pixels);Shelf::title(uiText("蓝牙音箱","BT speaker"),"A2DP");
 text(10,37,state==Off?uiText("蓝牙未开启","Bluetooth off"):note,state==Idle||state==Failed?196:314);
 if(state==Off){
  text(12,80,uiText("请将音箱切换到配对模式。","Put the speaker in pairing mode."));
  text(12,113,uiText("连接后，提示音由音箱播放。","Alerts will play on the speaker."));
  btn(12,152,296,40,uiText("开启并搜索","Enable and scan"));
 }else if(busy()){
  text(10,72,target.name[0]?target.name:uiText("蓝牙音箱","BT speaker"));
  if(state==Playing)btn(12,114,296,38,muted?uiText("取消静音并试听","Unmute and test"):uiText("试听提示音","Test tone"));
  if(state!=Waiting&&state!=Closing)btn(12,159,296,38,uiText("断开连接","Disconnect"));
 }else if(state==Idle||state==Scanning){
  for(int j=0;j<4&&page+j<count;j++){
   auto &d=list[page+j];char suffix[9];snprintf(suffix,sizeof suffix,"%02X%02X",d.addr[4],d.addr[5]);
   text(12,64+j*35,d.name[0]?d.name:uiText("未命名设备","Unnamed device"),260);text(272,64+j*35,suffix);rect(10,88+j*35,300,1);
  }
  if(count>4)btn(116,207,98,31,uiText("翻页","Next"));
  if(state==Idle)btn(6,207,104,31,uiText("搜索","Scan"));
 }
 if(state==Idle||state==Failed)btn(198,32,115,25,uiText("关闭并重启","Off & restart"));
}
static void tap(int x,int y){
 if(state==Off && y>=152&&y<=192){
  change(Booting,uiText("正在开启","Starting"));if(!init())change(Failed,uiText("开启失败","Start failed"));
 }else if((state==Idle||state==Failed)&&y>=32&&y<57&&x>=198)Reboot::ask(Reboot::Audio);
 else if(state==Playing&&y>=114&&y<=152){
  if(muted){muted=false;settings.putBool("mute",false);}cue(4096);
 }else if(state>=Connecting&&state<=Playing&&y>=159&&y<=197)close();
 else if(state==Scanning||state==Idle){
  if(y>=205){if(x<114&&state==Idle)scan();else if(count>4&&x>=116)page=(page+4<count?page+4:0);}
  if(y>=56&&y<196){
   int i=page+(y-56)/35;
   if(i<count){
    target=list[i];
    if(state==Scanning){change(Waiting,uiText("准备连接","Preparing"));if(esp_bt_gap_cancel_discovery()!=ESP_OK)connect();}
    else connect();
   }
  }
 }
 nextDraw=0;
}
}
