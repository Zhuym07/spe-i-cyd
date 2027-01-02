#pragma once
// SPFD: 8 x 10 scanlines, 152 pixels MSB first. SPFA echoes each part.
static uint8_t *txPic,*rxPic;
static char rxSource[13];
static unsigned rxId,rxUntil,txWhen;
static int txPart=-1,txTry,rxMask;
static bool inPad(){return screen==LINK20&&page==Pad;}
bool drawing(){return inPad()&&D1::mode==D1::Sign;}
static bool padOpen(){
 D1::leavePad();
 if(!D1::prepareInk()){status="LOW RAM";return false;}
 if(!D1::prepareUndo()){D1::leavePad();status="LOW RAM";return false;}D1::chatPad=D1::sketch=true;D1::mode=D1::Sign;page=Pad;nextDraw=0;return true;
}
void finishPad(){D1::chatPad=false;D1::leavePad();D1::mode=D1::Menu;page=Write;nextDraw=0;}
void showInk(const uint8_t* bits,int x,int y,int scale){
 for(int j=0;j<80;j++)for(int i=0;i<152;i++)
  if(bits[19*j+i/8]&(128>>(i%8)))rect(x+i*scale,y+j*scale,scale,scale);
}
bool inkFrame(const char* src,const uint8_t* b,int n){
 if(n!=9&&n!=199)return false;
 uint32_t id;memcpy(&id,b+4,4);int part=b[8];
 if(part>=8||!id||id>2147483647)return false;
 if(n==9){
  if(memcmp(b,"SPFA",4)||txPart!=part||id!=seq||strcmp(remote,src))return false;
  txTry=0;txWhen=millis()+12;
  if(++txPart==8){txPart=-1;result("ACK");}
  return true;
 }
 if(memcmp(b,"SPFD",4))return false;
 bool loop=!strcmp(src,"SELF");
 if(id!=rxId||strcmp(src,rxSource)){
  if(rxMask&&rxMask!=255&&int32_t(millis()-rxUntil)<0)return false;
  strcpy(rxSource,src);rxId=id;rxMask=0;
 }
 if(!rxPic)rxPic=(uint8_t*)malloc(1520);
 if(!rxPic)return false;
 if(!(rxMask&(1<<part))){
  memcpy(rxPic+part*190,b+9,190);rxMask|=1<<part;rxUntil=millis()+3000;
 }
 if(rxMask==255){
  bool seen=false;for(int i=0;i<count;i++)if(mail[i].seq==id&&!strcmp(mail[i].from,src))seen=true;
  if(!seen){
   auto pic=(uint8_t*)malloc(1520);if(!pic)return false;
   memcpy(pic,rxPic,1520);receive(src,id,"[INK]",pic);
  }
 }
 if(!loop){uint8_t ack[9];memcpy(ack,b,9);ack[3]='A';radio(src,(const char*)ack,9);}
 return true;
}
void inkTick(){
 if(txPart<0||int32_t(millis()-txWhen)<0)return;
 if(txTry>=4){txPart=-1;result("NO ACK");return;}
 uint8_t buf[199]={'S','P','F','D'};memcpy(buf+4,&seq,4);buf[8]=txPart;
 memcpy(buf+9,txPic+txPart*190,190);txTry++;
 bool loop=!strcmp(remote,"SELF"),group=!strcmp(remote,"ALL");
 bool ok=loop?inkFrame("SELF",buf,199):radio(remote,(const char*)buf,199);
 if((loop||group)&&ok){
  txTry=0;txWhen=millis()+(loop?1:55);
  if(++txPart==8){txPart=-1;result(loop?"LOOP":"BROADCAST");}
 }else txWhen=millis()+350;
}
bool queueInk(const char* to){
 if(!on||tries||txPart>=0||!txPic)return false;
 seq=esp_random()%2147483646+1;
 if(!strcmp(to,"SELF")){
  auto copy=(uint8_t*)malloc(1520);if(!copy){status="LOW RAM";return false;}
  memcpy(copy,txPic,1520);receive(to,seq,"[INK]",copy);result("LOOP");return true;
 }
 strcpy(remote,to);txPart=txTry=0;txWhen=millis();result("INK ...");return true;
}
void sendPad(){
 if(!D1::hasInk||tries||txPart>=0||!on)return;
 if(!txPic)txPic=(uint8_t*)malloc(1520);
 if(!txPic){status="LOW RAM";return;}
 memset(txPic,0,1520);
 bool any=false;
 for(int y=0;y<80;y++)for(int x=0;x<152;x++){
  int n=0;for(int j=0;j<2;j++)for(int i=0;i<2;i++)n+=D1::markAt(x*2+i,y*2+j);
  const int threshold[]={0,2,3,1};
  if(n>threshold[(x&1)+2*(y&1)]||n==1){txPic[y*19+x/8]|=128>>(x%8);any=true;}
 }
 if(any&&queueInk(target)){finishPad();page=Desk;}
}
void drawPad(){D1::draw();if(D1::mode!=D1::SizePanel)backKey();}
void padBack(){D1::back();if(D1::mode==D1::PadHome)finishPad();}
void tapPad(int x,int y){
 if(D1::mode==D1::Sign&&y>=193){
  if(x<102&&D1::hasInk)D1::mode=D1::Wipe;
  else if(x>=111&&x<214)sendPad();
 }else D1::tap(x,y);
 if(D1::mode==D1::PadHome)finishPad();
 nextDraw=0;
}
