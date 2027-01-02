// SPDX-License-Identifier: GPL-3.0-only
// Included in Notify. GATT callbacks on BTC own transaction buffers.
namespace IOS {
static constexpr uint8_t service[]={0xD0,0x00,0x2D,0x12,0x1E,0x4B,0x0F,0xA4,0x99,0x4E,0xCE,0xB5,0x31,0xF4,0x05,0x79};
static constexpr uint8_t ns[]={0xBD,0x1D,0xA2,0x99,0xE6,0x25,0x58,0x8C,0xD9,0x42,0x01,0x63,0x0D,0x12,0xBF,0x9F};
static constexpr uint8_t ds[]={0xFB,0x7B,0x7C,0xCE,0x6A,0xB3,0x44,0xBE,0xB5,0x4B,0xD6,0x24,0xE9,0xC6,0xEA,0x22};
static constexpr uint8_t cp[]={0xD9,0xD9,0xAA,0xFD,0xBD,0x9B,0x21,0x98,0xA8,0x49,0xE1,0x45,0xF3,0xD8,0xD1,0x69};
static constexpr uint8_t adv[]={2,1,6,17,0x15,0xD0,0x00,0x2D,0x12,0x1E,0x4B,0x0F,0xA4,0x99,0x4E,0xCE,0xB5,0x31,0xF4,0x05,0x79};
static uint8_t scanName[31];
struct Client {
 esp_gatt_if_t app;
 esp_bd_addr_t peer;
 uint16_t conn,first,last,source,data,control,ccc,gstart,gend,changed;
 uint32_t jobs[8];
 uint8_t count;
 bool opened,secure,searching,waiting,canceled,subscribed;
 volatile bool details,connected,purge;
 volatile uint32_t deadline;
 const char *volatile label;
 AncsFrame frame;
};
static Client* cl;
void fail(){st->failed=true;st->channel=0;}
void advertise(){
 esp_ble_adv_params_t a={};
 a.adv_int_min=0x30;a.adv_int_max=0x60;a.adv_type=ADV_TYPE_IND;
 a.own_addr_type=BLE_ADDR_TYPE_PUBLIC;a.channel_map=ADV_CHNL_ALL;
 a.adv_filter_policy=ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY;
 cl->label=Identity::pair;
 if(esp_ble_gap_start_advertising(&a))fail();
}
void search(){
 auto &c=*cl;
 if(!c.opened||!c.secure||c.searching||c.subscribed)return;
 c.first=c.last=c.gstart=c.gend=c.changed=0;c.searching=true;c.label="FIND ANCS";c.deadline=millis()+30000;
 if(esp_ble_gattc_search_service(c.app,c.conn,nullptr))fail();
}
void gap(esp_gap_ble_cb_event_t e,esp_ble_gap_cb_param_t* p){
 if(!st||st->closing)return;
 auto &c=*cl;
 switch(e){
 case ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT:
  if(p->adv_data_raw_cmpl.status||esp_ble_gap_config_scan_rsp_data_raw(scanName,scanName[0]+1))fail();
  break;
 case ESP_GAP_BLE_SCAN_RSP_DATA_RAW_SET_COMPLETE_EVT:
  if(p->scan_rsp_data_raw_cmpl.status)fail();else advertise();break;
 case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
  if(p->adv_start_cmpl.status)fail();break;
 case ESP_GAP_BLE_SEC_REQ_EVT:
  esp_ble_gap_security_rsp(p->ble_security.ble_req.bd_addr,true);break;
 case ESP_GAP_BLE_NC_REQ_EVT:
  memcpy(st->ask,p->ble_security.key_notif.bd_addr,6);
  st->code=p->ble_security.key_notif.passkey;st->confirm=true;break;
 case ESP_GAP_BLE_AUTH_CMPL_EVT:
  st->confirm=false;
  if(!p->ble_security.auth_cmpl.success){c.label="PAIR FAILED";esp_ble_gap_disconnect(c.peer);return;}
  memcpy(st->owner,p->ble_security.auth_cmpl.bd_addr,6);
  st->save=true;c.secure=true;st->known=true;search();break;
 default:break;
 }
}
uint16_t characteristic(const uint8_t* b){
 auto &c=*cl;esp_bt_uuid_t uuid={};uuid.len=16;memcpy(uuid.uuid.uuid128,b,16);
 esp_gattc_char_elem_t x;uint16_t cnt=1;
 if(esp_ble_gattc_get_char_by_uuid(c.app,c.conn,c.first,c.last,uuid,&x,&cnt)||!cnt)return 0;
 return x.char_handle;
}
void subscribe(uint16_t h){
 if(esp_ble_gattc_register_for_notify(cl->app,cl->peer,h))fail();
}
void push(const char *s){
 Card msg={};strlcpy(msg.body,s,sizeof(msg.body));xQueueSend(st->queue,&msg,0);
}
void next(){
 auto &c=*cl;
 if(!c.count||c.waiting||!c.subscribed)return;
 unsigned id=c.jobs[0];memmove(c.jobs,c.jobs+1,4*(--c.count));
 c.frame.reset(id,c.details);c.waiting=true;c.canceled=false;c.deadline=millis()+12000;
 uint8_t b[]={0,0,0,0,0,0,1,48,0,3,96,0};
 memcpy(b+1,&id,4);
 if(esp_ble_gattc_write_char(c.app,c.conn,c.control,c.frame.detail?sizeof b:6,b,ESP_GATT_WRITE_TYPE_RSP,ESP_GATT_AUTH_REQ_NONE))fail();
}
void incoming(uint16_t h,const uint8_t* v,unsigned n){
 auto &c=*cl;
 if(h&&h==c.changed){esp_ble_gap_disconnect(c.peer);return;}
 if(h==c.source&&n==8){
  unsigned id=AncsFrame::get(v+4);
  if(v[0]==2){
   if(c.waiting&&c.frame.uid==id)c.canceled=true;
   for(int i=0;i<c.count;i++)if(c.jobs[i]==id){--c.count;memmove(c.jobs+i,c.jobs+i+1,4*(c.count-i));break;}
   return;
  }
  if(v[0]!=0||(v[1]&8))return; // only newly added, not pre-existing
  if(!c.control||!c.data){push("iPhone / New notification");return;}
  if(c.count<8)c.jobs[c.count++]=id;
  next();
 }else if(h==c.data&&c.waiting){
  Card m={};int r=c.frame.feed(v,n,m.body);
  if(!r)return;
  if(!c.canceled&&(!c.frame.detail||c.details)){
   if(r>0&&c.frame.app){
    m.app=c.frame.app;
    if(c.frame.detail)strlcpy(m.title,c.frame.title,sizeof m.title);
    xQueueSend(st->queue,&m,0);
   }else push(r>0?m.body:"iPhone / New notification");
  }
  c.waiting=false;c.deadline=0;next();
 }
}
void client(esp_gattc_cb_event_t e,esp_gatt_if_t app,esp_ble_gattc_cb_param_t *p){
 if(!st||st->closing)return;
 auto &c=*cl;
 switch(e){
 case ESP_GATTC_REG_EVT:
  c.app=app;
  if(p->reg.status||esp_ble_gap_config_adv_data_raw((uint8_t*)adv,sizeof adv))fail();break;
 case ESP_GATTC_CONNECT_EVT:
  if(c.connected)break;
  memcpy(c.peer,p->connect.remote_bda,6);c.connected=true;c.label="PAIRING";c.deadline=millis()+60000;
  if(esp_ble_gattc_open(c.app,c.peer,p->connect.ble_addr_type,true))fail();
  break;
 case ESP_GATTC_OPEN_EVT:
  if(p->open.status!=ESP_GATT_OK){fail();break;}
  c.conn=p->open.conn_id;c.opened=true;
  if(c.secure)search();else if(esp_ble_set_encryption(c.peer,ESP_BLE_SEC_ENCRYPT_MITM))fail();
  break;
 case ESP_GATTC_SEARCH_RES_EVT:{
  auto &s=p->search_res;
  if(s.srvc_id.uuid.len==2&&s.srvc_id.uuid.uuid.uuid16==0x1801){c.gstart=s.start_handle;c.gend=s.end_handle;}
  if(s.srvc_id.uuid.len==16&&!memcmp(s.srvc_id.uuid.uuid.uuid128,service,16)){
   c.first=s.start_handle;c.last=s.end_handle;
  }break;}
 case ESP_GATTC_SEARCH_CMPL_EVT:
  c.searching=false;
  if(!c.first){
   c.label="NO ANCS / RETRY";c.deadline=millis()+15000;
   if(c.gstart){
    esp_bt_uuid_t u={};u.len=2;u.uuid.uuid16=0x2a05;
    esp_gattc_char_elem_t x;uint16_t cnt=1;
    if(!esp_ble_gattc_get_char_by_uuid(c.app,c.conn,c.gstart,c.gend,u,&x,&cnt)&&cnt){
     c.changed=x.char_handle;subscribe(c.changed);
    }
   }
   break;
  }
  c.source=characteristic(ns);c.data=characteristic(ds);c.control=characteristic(cp);
  if(!c.source){fail();break;}
  c.label="ALLOW ON IPHONE";c.deadline=millis()+60000;
  subscribe(c.data&&c.control?c.data:c.source);break;
 case ESP_GATTC_REG_FOR_NOTIFY_EVT:{
  uint16_t h=p->reg_for_notify.handle,count=1;esp_bt_uuid_t u={};u.len=2;u.uuid.uuid16=0x2902;
  esp_gattc_descr_elem_t d;uint8_t value[]={uint8_t(h==c.changed?2:1),0};
  if(p->reg_for_notify.status||esp_ble_gattc_get_descr_by_char_handle(c.app,c.conn,h,u,&d,&count)||!count){fail();break;}
  c.ccc=h;
  if(esp_ble_gattc_write_char_descr(c.app,c.conn,d.handle,2,value,ESP_GATT_WRITE_TYPE_RSP,ESP_GATT_AUTH_REQ_NONE))fail();
  break;}
 case ESP_GATTC_WRITE_DESCR_EVT:
  if(p->write.status){fail();break;}
  if(c.ccc==c.changed)break;
  if(c.ccc==c.data)subscribe(c.source);
  else{c.subscribed=true;c.label="iPhone / ANCS";st->channel=1;c.deadline=0;next();}
  break;
 case ESP_GATTC_NOTIFY_EVT:
  if(c.secure&&p->notify.conn_id==c.conn)incoming(p->notify.handle,p->notify.value,p->notify.value_len);break;
 case ESP_GATTC_WRITE_CHAR_EVT:
  if(p->write.status&&c.waiting){c.waiting=false;c.deadline=0;next();}break;
 case ESP_GATTC_SRVC_CHG_EVT:
  if(c.connected)esp_ble_gap_disconnect(c.peer);break;
 case ESP_GATTC_DISCONNECT_EVT:
  c.details=false;c.purge=true;c.changed=0;
  st->channel=0;st->confirm=false;c.connected=c.opened=c.secure=c.waiting=c.subscribed=c.searching=false;
  c.count=0;c.deadline=0;c.source=c.control=c.data=0;
  if(!st->failed)advertise();break;
 default:break;
 }
}
bool start(){
 cl=new(std::nothrow) Client{};if(!cl)return false;
 cl->label="STARTING";
 size_t n=strlen(Identity::link);
 if(n>sizeof(scanName)-2)return false;
 scanName[0]=n+1;scanName[1]=9;memcpy(scanName+2,Identity::link,n);
 esp_bt_controller_config_t cfg=BT_CONTROLLER_INIT_CONFIG_DEFAULT();cfg.mode=ESP_BT_MODE_BLE;
 if(esp_bt_controller_init(&cfg)||
 esp_bt_controller_enable(ESP_BT_MODE_BLE)||esp_bluedroid_init()||esp_bluedroid_enable())return false;
 uint8_t auth=ESP_LE_AUTH_REQ_SC_MITM_BOND,io=ESP_IO_CAP_IO,key=16,keys=ESP_BLE_ENC_KEY_MASK|ESP_BLE_ID_KEY_MASK;
 return !esp_ble_gap_register_callback(gap)&&!esp_ble_gattc_register_callback(client)&&
 !esp_ble_gap_set_device_name(Identity::link)&&
 !esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE,&auth,1)&&
 !esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE,&io,1)&&
 !esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE,&key,1)&&
 !esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY,&keys,1)&&
 !esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY,&keys,1)&&!esp_ble_gattc_app_register(0x19);
}
void tick(){
 if(!cl||st->failed)return;
 if(cl->purge){
  cl->purge=false;memset(st->inbox,0,sizeof st->inbox);st->n=st->index=0;
  st->popup=false;st->unread=false;xQueueReset(st->queue);nextDraw=0;
 }
 auto due=cl->deadline;
 if(due&&int32_t(millis()-due)>=0){cl->deadline=0;esp_ble_gap_disconnect(cl->peer);}
}
void forget(){
 if(st->known){
  esp_ble_remove_bond_device(st->owner);settings.remove("iosMAC");delay(450);
 }
 restartNotice();
}
}
