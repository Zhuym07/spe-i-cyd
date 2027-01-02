#pragma once
const char *quick(int i){
 static const char* q[][2]={{"收到。","Copy."},{"正在赶来。","On my way."},{"请原地等待。","Stay there."},{"需要支援。","Need help."}};
 return q[i][englishUI];
}
const char *row(int i){return i==0?"1234567890":i==1?"QWERTYUIOP":i==2?"ASDFGHJKL.":"ZXCVBNM ?!";}
void wrap(const char* s,int y){
 int x=14;auto p=(const uint8_t*)s;
 while(*p){
  int lead=*p++;auto cp=Shelf::utf(lead,[&](){return *p?int(*p++):-1;});
  int w=Shelf::width(cp);if(x+w>302){x=14;y+=20;}if(y>180)return;
  Shelf::paint(x,y,cp);x+=w;
 }
}
void draw(){
 using Shelf::btn;using Shelf::text;
 memset(pixels,0,sizeof pixels);
 if(page==Pad){drawPad();return;}
 Shelf::title(uiText("近场通讯","Radio"),on?me:"LAB 20");
 if(page==Desk){
  // Ruled message slip and a bottom row of tools.
  rect(9,37,302,86);rect(11,39,298,82,0);
  rect(21,121,16,4);rect(23,125,8,4);
  for(int y=65;y<120;y+=24)for(int x=18;x<304;x+=4)rect(x,y,2,1,4);
  text(18,44,count?String(unread?"* ":"< ")+mail[0].from:uiText("还没有消息","No messages"));
  text(210,44,status,306);
  if(count&&mail[0].pic){
   for(int y=0;y<80;y++)for(int x=0;x<152;x++)if(mail[0].pic[19*y+x/8]&(128>>(x%8)))rect(118+x/2,71+y/2,1,1);
  }else if(count)text(18,71,mail[0].body,300);
  text(18,96,String(count)+" / 8");text(226,96,uiText("收信 >","Read >"));
  btn(9,133,148,32,uiText("写信 / 画图","Write / Draw"));
  btn(163,133,148,32,uiText("手机输入","Phone"));
  btn(9,170,148,32,uiText("本机测试","Loopback"));
  btn(163,170,148,32,on?uiText("关闭通讯","Turn off"):uiText("开启通讯","Turn on"));
  text(10,216,!strcmp(status,"BT BUSY")?uiText("请重启后先开通讯","Restart for radio"):uiText("明文  /  临时记录","Plain text / RAM"));
 }else if(page==Read){
  if(mail[index].pic){
   showInk(mail[index].pic,8,37,2);
  }else{
   text(14,41,mail[index].from);
   for(int y=84;y<=144;y+=20)for(int x=12;x<306;x+=4)rect(x,y,2,1,4);
   wrap(mail[index].body,67);
  }
  btn(5,202,44,35,"<");btn(53,202,44,35,">");
  btn(101,202,113,35,uiText("回复","Reply"));
  rect(6,5,308,26);text(12,10,mail[index].from,192,0);text(233,10,String(index+1)+" / "+count,306,0);
 }else if(page==Nearby){
  btn(10,36,146,36,uiText("本机回环","Loopback"));btn(163,36,146,36,uiText("广播","Broadcast"));
  for(int i=0;i<6;i++)if(live(peers[i]))btn(10+i%2*153,78+i/2*42,146,37,peers[i].addr);
 }else if(page==Write){
  text(12,40,String("TO  ")+target);
  for(int i=0;i<4;i++)btn(10+i%2*153,66+i/2*45,146,39,quick(i));
  btn(10,157,146,40,uiText("键盘","Keyboard"));btn(163,157,146,40,uiText("手写","Draw"));
 }else if(page==Keys){
  text(10,38,draft.substring(draft.length()>34?draft.length()-34:0)+"_");
  for(int i=0;i<4;i++)for(int j=0;j<10;j++)btn(5+31*j,61+35*i,30,34,String(row(i)[j]));
  btn(5,204,82,34,"DEL");btn(91,204,119,34,"SEND");
 }else if(page==Mobile){
  if(qrN){
   int pad=(164-4*qrN)/2;
   for(int y=0;y<qrN;y++)for(int x=0;x<qrN;x++)if(qr[y][x/8]&(128>>(x%8)))rect(4+pad+4*x,34+pad+4*y,4,4);
  }else text(12,100,"Manual Wi-Fi");
  text(175,40,uiText("扫码连接热点","Scan to join"));
  text(175,66,ssid);text(175,87,pwd);
  text(175,115,uiText("未弹出请打开","Open if needed"));
  text(175,135,"192.168.4.1");
  btn(174,159,137,39,uiText("关闭热点","Stop AP"));
  text(10,215,String((expiry-millis())/1000)+"s  "+uiText("共享最近八条","Shares 8 msgs"));
 }
 backKey();
}
void open(){page=Desk;enter(LINK20);}
void back(){
 if(page==Desk){enter(MENU);return;}
 if(page==Pad){padBack();return;}
 if(page==Mobile)endPhone();
 page=page==Keys?Write:Desk;
 nextDraw=0;
}
void post(const char* s){
 if(!*s)return;
 page=Desk;
 if(!send(target,s))status=tries?"BUSY":"TX FAIL";
}
void tap(int x,int y){
 nextDraw=0;
 if(page==Desk){
  if(y>=37&&y<123){if(count){index=0;page=Read;unread=false;}else status="EMPTY";return;}
  if(y<133||y>=202)return;
  if(y>=170&&x>=160){if(on)stop();else start();return;}
  if(!on){start();if(!on)return;}
  if(y<165){if(x<160)page=Nearby;else startPhone();}
  else if(y>=170){if(!send("SELF","The Storm is coming."))status="BUSY";}
 }else if(page==Read&&y>=202){
  if(x<51)index=max(0,index-1);
  else if(x<100)index=min(count-1,index+1);
  else{if(!on)start();if(!on){page=Desk;return;}strcpy(target,mail[index].from);page=Write;}
 }else if(page==Nearby&&y>=36&&y<204){
  if(y<73)strcpy(target,x<160?"SELF":"ALL");
  else{if(y<78)return;int i=(y-78)/42*2+(x>=160);if(i>=6||!live(peers[i]))return;strcpy(target,peers[i].addr);}
  page=Write;
 }else if(page==Write){
  if(y>=157&&y<197){if(x>=160){if(!padOpen())page=Desk;}else{draft="";page=Keys;}}
  else if(y>=66&&y<156&&(y-66)%45<39)post(quick((y-66)/45*2+(x>=160)));
 }else if(page==Keys){
  if(y>=204){if(x<87){if(draft.length())draft.remove(draft.length()-1);}else if(x>=91&&x<210)post(draft.c_str());}
  else if(y>=61&&y<201&&x>=5&&x<315&&draft.length()<96)draft+=row((y-61)/35)[(x-5)/31];
 }else if(page==Mobile&&x>=174&&y>=159&&y<199)endPhone();
}
