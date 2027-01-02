// SPDX-License-Identifier: GPL-3.0-only
namespace LinkSwitch {
enum Target:uint8_t {None,Printer,Audio,Book,Radio,Wifi};
static Target target=None;
static Screen previous;
static bool error;
bool request(Target to){
 if(!Notify::st)return false;
 target=to;previous=screen;error=false;enter(LINK_SWITCH);return true;
}
void cancel(){
 if(previous==INBOX)Shelf::dirty=true;
 enter(previous);
}
void draw(){
 using Shelf::text;using Shelf::btn;
 memset(pixels,0,sizeof pixels);
 Shelf::title(uiText("手机通知已开启","Phone alerts active"),target==Wifi?"WI-FI":target==Audio?"AUDIO":target==Radio?"RADIO":"PRINT");
 text(14,43,uiText("切换功能前需关闭通知并重启","Turn off alerts and restart first."));
 text(14,67,error?uiText("保存失败，请重试","Save failed. Try again."):
  target==Book?uiText("重启后请重新打开原文档","Reopen the file after restart."):
  uiText("两种方式都保留手机配对","Both options keep your pairing."),312,2);
 btn(12,98,296,43,uiText("仅本次关闭并重启","Restart once without alerts"));
 btn(12,151,296,43,uiText("永久关闭并重启","Turn off alerts and restart"));
 backKey();
}
void tap(int x,int y){
 if(x<12||x>=308)return;
 bool once=y>=98&&y<141;
 if(!once&&!(y>=151&&y<194))return;
 if(previous==INBOX&&Shelf::file){Shelf::msg="";Shelf::save();if(Shelf::msg.length()){error=true;return;}}
 // Only the explicit permanent choice changes the boot preference.
 if(settings.putUChar("linkNext",uint8_t(target))!=1){error=true;return;}
 if(!once&&settings.putUChar("linkBoot",0)!=1){settings.remove("linkNext");error=true;return;}
 if(previous==INBOX)Shelf::close();
 restartNotice();
}
bool resume(){
 auto to=settings.getUChar("linkNext",0);
 if(!to)return false;
 if(!settings.remove("linkNext")||esp_reset_reason()!=ESP_RST_SW||!calibrated)return false;
 switch(to){
 case Printer:D1::open();break;
 case Audio:enter(BT_MENU);break;
 case Book:Shelf::launch();break;
 case Wifi:enter(NET_MENU);break;
 case Radio:Link20::open();break;
 default:return false;
 }
 return true;
}
}
