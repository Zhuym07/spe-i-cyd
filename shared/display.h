#pragma once
#include <SPI.h>
#include <Preferences.h>
SPIClass lcd(HSPI);
constexpr int CS=15,DC=2,BL=21,RED=4;
int mode;
constexpr uint8_t duties[]={51,102,153,204,255};
uint8_t brightness=4,greenLevel=0;
bool pwmReady=false;
void backlight(bool on){
 if(pwmReady)ledcWrite(0,on?duties[brightness]:0);
 else digitalWrite(BL,on?HIGH:LOW);
}
void cmd(uint8_t c,int arg=-1){
 digitalWrite(DC,LOW);lcd.transfer(c);digitalWrite(DC,HIGH);
 if(arg>=0)lcd.transfer(arg);
}
uint32_t probe(uint8_t reg,int n){
 digitalWrite(CS,LOW);cmd(reg);
 lcd.transfer(0);
 uint32_t v=0;
 while(n--)v=(v<<8)|lcd.transfer(0);
 digitalWrite(CS,HIGH);return v;
}
void regWrite(uint8_t r,std::initializer_list<uint8_t> data){
 digitalWrite(CS,LOW);cmd(r);
 for(auto b:data)lcd.transfer(b);
 digitalWrite(CS,HIGH);
}
void report(){
 Serial.printf("ID04=%06x D3=%06x power=%02x madctl=%02x fmt=%02x\n",
  probe(4,3),probe(0xd3,3),probe(10,1),probe(11,1),probe(12,1));
}
// Manual presets also work on boards with no SDO connection.
enum PanelPreset : uint8_t { AUTO_LCD, ILI_STD, ST_STD, ILI_ALT, NATIVE_LCD, PANEL_COUNT };
uint8_t preset=AUTO_LCD;
bool reverseRows=false;
constexpr bool stSignature(uint32_t id){
 return (id&0xffff)==0x8552 || (id&0xffff)==0x8585;
}
constexpr bool selectST(uint8_t p,uint32_t a,uint32_t b,uint32_t d3){
 return p==ST_STD || (p==AUTO_LCD && (d3&0xffff)!=0x9341 &&
                      a==b && stSignature(a));
}
constexpr bool nativeLayout(uint8_t p,bool nativeGreen,bool swapGreen){
 return p==NATIVE_LCD || (p==AUTO_LCD && nativeGreen && !swapGreen);
}
static_assert(!selectST(AUTO_LCD,0xc0d9ff,0x40d9ff,0xffffff),"original CYD");
static_assert(selectST(AUTO_LCD,0x858552,0x858552,0),"ST ID");
static_assert(!selectST(AUTO_LCD,0x858552,0x858552,0x9341),"ILI ID");
static_assert(selectST(ST_STD,0,0,0) && !selectST(ILI_ALT,0xffffff,0xffffff,0xffffff),"blind selection");
static_assert(nativeLayout(AUTO_LCD,true,false) && !nativeLayout(AUTO_LCD,true,true)
 && !nativeLayout(AUTO_LCD,false,false) && !nativeLayout(AUTO_LCD,false,true),"GRAM layout");
void window(int w,int h){
 cmd(0x2a);lcd.write16(0);lcd.write16(w-1);
 cmd(0x2b);lcd.write16(0);lcd.write16(h-1);cmd(0x2c);
}
bool wide(uint8_t flags){
 regWrite(0x36,{flags});
 digitalWrite(CS,LOW);
 window(320,3);
 for(int i=0;i<640;i++)lcd.write16(i<240?0:i<320?0xf800:0x07e0);
 cmd(0x2b);lcd.write16(1);lcd.write16(2);
 digitalWrite(CS,HIGH);
 uint32_t c=probe(0x2e,3);
 Serial.printf("MADCTL=%02x row1=%06x (green=320)\n",flags,c);
 return (c&0x00c000)==0x00c000 && !(c&0xc000c0);
}
void panel(){
 backlight(false);
 lcd.beginTransaction(SPISettings(2000000,MSBFIRST,SPI_MODE0));
 regWrite(1,{});delay(160);
 report();
 uint32_t id=probe(4,3), id2=probe(4,3), d3=probe(0xd3,3);
 bool st=selectST(preset,id,id2,d3);
 Serial.printf("LCD preset=%u ID=%06x/%06x D3=%06x ST=%d\n",preset,id,id2,d3,st);
 if(st){
  regWrite(0x11,{});delay(150);
  regWrite(0xb2,{12,12,0,0x33,0x33});
  regWrite(0xb7,{0x35});regWrite(0xbb,{0x19});
  regWrite(0xc0,{0x2c});regWrite(0xc2,{1});regWrite(0xc3,{0x12});
  regWrite(0xc4,{0x20});regWrite(0xc6,{15});regWrite(0xd0,{0xa4,0xa1});
 }else if(preset==ILI_ALT){
  // Conservative DCS path for 9341V-compatible panels with factory tuning.
  // Leave factory power, VCOM and gamma values alone.
  regWrite(0x11,{});delay(180);
  regWrite(0x13,{});delay(20);
 }else{
  regWrite(0xef,{3,0x80,2});regWrite(0xcf,{0,0xc1,0x30});
  regWrite(0xed,{0x64,3,0x12,0x81});regWrite(0xe8,{0x85,0,0x78});
  regWrite(0xcb,{0x39,0x2c,0,0x34,2});regWrite(0xf7,{0x20});
  regWrite(0xea,{0,0});regWrite(0xc0,{0x23});regWrite(0xc1,{0x10});
  regWrite(0xc5,{0x3e,0x28});regWrite(0xc7,{0x86});
  regWrite(0xb1,{0,0x1b});regWrite(0xb6,{8,0x82,0x27});
  regWrite(0xf2,{0});regWrite(0x26,{1});
  regWrite(0x11,{});delay(150);
 }
 digitalWrite(CS,LOW);
 cmd(0x3a,0x55);
 digitalWrite(CS,HIGH);
 bool nativeWide=preset==AUTO_LCD && wide(0);
 bool swappedWide=preset==AUTO_LCD && wide(0x20);
 reverseRows=nativeLayout(preset,nativeWide,swappedWide);
 uint8_t flags=(reverseRows?0xc0:0x20)^(mode&1?0xc0:0)^(mode&4?8:0);
 if(!st && !reverseRows)flags^=8; // BGR glass on standard ILI modules
 Serial.printf("USB right, MADCTL=%02x reverseRows=%d\n",flags,reverseRows);
 digitalWrite(CS,LOW);
 cmd(0x36,flags);
 cmd((bool(mode&2)^st)?0x21:0x20);
 cmd(0x13);cmd(0x29);delay(100);
 digitalWrite(CS,HIGH);
 report();
 lcd.endTransaction();
}
void initLCD(Preferences& settings){
mode=settings.getUChar("mode",0)&7;
 preset=settings.getUChar("lcdPreset",AUTO_LCD);
 if(preset>=PANEL_COUNT)preset=AUTO_LCD;
  uint8_t look=settings.getUChar("lcdLook",4);
 if(look<25){brightness=look%5;greenLevel=look/5;}
 pwmReady=ledcSetup(0,20000,8)>0;
 if(pwmReady){ledcWrite(0,0);ledcAttachPin(BL,0);}
 lcd.begin(14,12,13,15);
 panel();
}
