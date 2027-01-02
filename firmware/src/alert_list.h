// SPDX-License-Identifier: GPL-3.0-only
const char* countTag(){
 static char tag[5];int n=0;
 if(st)for(int i=0;i<st->n;i++)n+=st->inbox[i].fresh;
 if(!n)return nullptr;
 snprintf(tag,sizeof tag,"%d",n);return tag;
}
void openList(){detail=false;page=0;listOrigin=MENU;enter(ALERTS);}
void backList(){
 if(detail){detail=false;nextDraw=0;return;}
 if(listOrigin==IDLE)idleStart();else enter(MENU);
}
void turnList(int d){
 if(!st||!st->n)return;
 if(detail)show(constrain(st->index+d,0,st->n-1));
 else page=constrain(page+d,0,(st->n-1)/3);
 nextDraw=0;
}
void drawList(){
 using Shelf::text;using Shelf::btn;
 memset(pixels,0,sizeof pixels);
 int n=st?st->n:0;
 if(!n){
  detail=false;page=0;Shelf::title(uiText("通知","Alerts"),"00");
  envelope(147,82);
  text(111,117,uiText("暂无通知","No alerts"));
  if(!st)text(48,153,uiText("请在设置中开启手机通知","Enable alerts in Settings"),310,2);
  backKey();return;
 }
 if(detail){
  auto &c=st->inbox[st->index];auto p=parts(c);
  Shelf::title(uiText("通知","Alert"),String(st->index+1)+"/"+n);
  if(c.app){
   const auto &name=AppNames::names[c.app];
   text(14,43,uiText(name.zh,name.en),247);
   if(c.title[0]&&String(c.title)!=name.zh&&!String(c.title).equalsIgnoreCase(name.en)){
    text(14,77,c.title,309);Link20::wrap(p.body.c_str(),103);
   }else Link20::wrap(p.body.c_str(),77);
  }else{ text(14,43,p.sender,247);Link20::wrap(p.body.c_str(),77); }
  text(257,43,when(c),311,2);rect(13,66,294,1);
 }else{
  Shelf::title(uiText("通知","Alerts"),String(page+1)+"/"+((n+2)/3));
  for(int j=0;j<3&&page*3+j<n;j++){
   auto &c=st->inbox[page*3+j];int y=39+j*55;auto p=parts(c);
   if(c.fresh){rect(12,y+5,8,8);rect(14,y+3,4,12);}
   text(28,y,p.sender,244);text(257,y,when(c),311,2);
   text(28,y+22,p.body,305,2);rect(11,y+48,298,1,4);
  }
 }
 btn(8,208,42,29,"<");btn(55,208,42,29,">");
 btn(103,208,109,29,detail?uiText("删除","Delete"):uiText("全部已读","Read all"));
 backKey();
}
void listTap(int x,int y){
 if(!st||!st->n)return;
 auto &a=*st;nextDraw=0;
 if(y>=205){
  if(x<100){turnList(x<53?-1:1);return;}
  if(x<103||x>212)return;
  if(detail){
   memmove(a.inbox+a.index,a.inbox+a.index+1,(a.n-a.index-1)*sizeof(Card));
   a.inbox[--a.n]=Card{};detail=false;page=min(page,max(0,a.n-1)/3);a.index=0;
  }else for(int i=0;i<a.n;i++)a.inbox[i].fresh=false;
 }else if(!detail&&y>=34&&y<199){
  int i=page*3+(y-34)/55;if(i<a.n)show(i);
 }
}
void option(int y,const char* name,bool enabled){
 Shelf::text(14,y+9,name,220);
 Shelf::btn(240,y+3,67,27,enabled?uiText("开","On"):uiText("关","Off"));
 rect(12,y+33,296,1,4);
}
