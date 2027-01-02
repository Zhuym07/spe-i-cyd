#pragma once
static const char html[] PROGMEM=R"WEB(<!doctype html><html lang="zh"><meta charset=utf-8><meta name=color-scheme content="only light"><meta name=viewport content="width=device-width,initial-scale=1"><title>SPF-I · 通讯</title>
<style>
*{box-sizing:border-box}body{max-width:520px;margin:0 auto;background:#edeede;color:#213c2b;font:16px system-ui;padding:18px 15px 36px}header,nav,.row,footer{display:flex;align-items:center;gap:6px}header{border-bottom:3px double;padding-bottom:12px;margin-bottom:15px}b{font:bold 23px monospace;letter-spacing:2px}small,#status{font:13px monospace;color:#49604a}#status{margin-left:auto}button,select,textarea,input{font:inherit;color:inherit}select,button{background:transparent;border:1px solid #849075;border-radius:5px;min-height:42px;padding:0 11px;cursor:pointer}button[aria-pressed=true],#send{background:#203d29;color:#eff9ce}button:disabled{opacity:.46}select{margin-left:auto;min-width:0;max-width:53%;font:14px monospace}canvas,textarea{display:block;width:100%;background:#d9eab0;box-shadow:inset 0 0 0 1px #819366;border:0;border-radius:4px;margin:12px 0;image-rendering:pixelated}canvas{touch-action:none;aspect-ratio:152/80}textarea{resize:vertical;padding:12px;line-height:1.6;height:116px}.row button{flex:1;padding:0 4px}footer{margin:10px 0 22px}#send{margin-left:auto;min-width:90px}h2{font-size:14px;border-bottom:1px solid #97a68a;padding-bottom:7px}article{background:#fafbf0;padding:10px 12px;margin-bottom:9px;border-left:3px solid #72905a}article p{overflow-wrap:anywhere;margin:5px 0}article canvas{margin:6px 0 0;touch-action:auto}article small{letter-spacing:1px}[hidden]{display:none!important}#note{font-size:13px}#count{font:13px monospace}#log:empty:before{content:'暂无消息';color:#6c8168;font-size:14px}#pad{cursor:crosshair}
html,canvas,textarea,select,button{color-scheme:only light}
canvas{background:#e4f1bd;forced-color-adjust:none}
@media(prefers-color-scheme:dark){
 body{background:#14231c;color:#e5efcf}small,#status,#log:empty:before{color:#b9cead}
 select,button,article{background:#23372a;color:#e5efcf}
 button[aria-pressed=true],#send{background:#cbeb92;color:#112b1a}
 textarea,canvas{color:#112b1a;background:#e4f1bd}
}
</style>
<header><b>SPF-I</b><small id=id></small><span id=status>连接中</span></header>
<nav><button id=ink aria-pressed=true>手写</button><button id=txt aria-pressed=false>文字</button><select id=to aria-label="收件人"><option value=SELF>本机</option></select></nav>
<section id=draw><canvas id=pad width=152 height=80></canvas><div class=row><button id=pen aria-pressed=true>细笔</button><button id=erase>橡皮</button><button id=undo>撤销</button><button id=clear>清空</button></div></section>
<textarea hidden id=msg maxlength=96 placeholder="写消息"></textarea>
<footer><small id=count>明文</small><span id=note role=status></span><button id=send disabled>发送</button></footer>
<h2>收信</h2><div id=log></div>
<script>
const $=k=>document.getElementById(k),pad=$('pad'),ctx=pad.getContext('2d'),stack=[],enc=new TextEncoder();
let ink=true,rubber=false,size=1,prev=null,active=null,busy=false,online=false,last='',loading=false,received=[],chosen='SELF';
const press=(id,v)=>$(id).setAttribute('aria-pressed',v?'true':'false');
const paper='#e4f1bd',penColor='#112b1a';
function blank(c){c.fillStyle=paper;c.fillRect(0,0,152,80)}
blank(ctx);
function pack(){let a=ctx.getImageData(0,0,152,80).data,b=new Uint8Array(1520);for(let i=0;i<12160;i++)if(a[i*4]<128)b[i>>3]|=128>>(i&7);return b}
function check(){
 let v=$('msg').value,n=enc.encode(v).length;
 $('count').textContent=ink?'明文':n+'/96 B';
 $('send').disabled=busy||!online||active!==null||(ink?!pack().some(Boolean):!n||n>96||/[\x00-\x1f\x7f\uD800-\uDFFF]/.test(v));
 $('undo').disabled=!stack.length||busy;$('to').disabled=busy;
}
function mode(v){if(busy)return;ink=v;press('ink',v);press('txt',!v);$('draw').hidden=!v;$('msg').hidden=v;$('note').textContent='';check()}
$('ink').onclick=()=>mode(true);$('txt').onclick=()=>mode(false);$('msg').oninput=check;
function tool(v){rubber=v;press('pen',!v);press('erase',v)}
$('pen').onclick=()=>{if(!rubber)size=size===1?3:1;tool(false);$('pen').textContent=size===1?'细笔':'粗笔'};
$('erase').onclick=()=>tool(true);
function save(){stack.push(ctx.getImageData(0,0,152,80));if(stack.length>24)stack.shift()}
$('undo').onclick=()=>{if(!busy&&stack.length)ctx.putImageData(stack.pop(),0,0);check()};
$('clear').onclick=()=>{if(!busy){save();blank(ctx);check()}};
function stroke(e){
 let r=pad.getBoundingClientRect(),x=Math.max(0,Math.min(151,Math.floor((e.clientX-r.left)*152/r.width))),y=Math.max(0,Math.min(79,Math.floor((e.clientY-r.top)*80/r.height)));
 let [a,b]=prev||[x,y],steps=Math.max(1,Math.abs(a-x),Math.abs(b-y)),w=rubber?9:size,h=w>>1;
 ctx.fillStyle=rubber?paper:penColor;
 for(let i=0;i<=steps;i++){let l=Math.round(a+(x-a)*i/steps)-h,t=Math.round(b+(y-b)*i/steps)-h;ctx.fillRect(l,t,w,w)}
 prev=[x,y]
}
pad.onpointerdown=e=>{if(busy||active!==null)return;active=e.pointerId;pad.setPointerCapture(active);save();stroke(e);check()};
pad.onpointermove=e=>{if(active===e.pointerId)stroke(e)};
pad.onpointerup=pad.onpointercancel=pad.onlostpointercapture=e=>{if(active===e.pointerId){if(e.type==='pointerup')stroke(e);active=prev=null;check()}};
function show(canvas,buf){
 let c=canvas.getContext('2d');blank(c);c.fillStyle=penColor;for(let i=0;i<12160;i++)if(buf[i>>3]&(128>>(i&7)))c.fillRect(i%152,i/152|0,1,1)
}
const statusMap={READY:'在线',LOOP:'本机已收',ACK:'已送达','NO ACK':'未确认',BROADCAST:'已广播',WAIT:'等待回执','INK ...':'发送中',ERROR:'发送失败'};
async function refresh(){
 if(loading||busy)return;loading=true;
 try{
 const a=await(await fetch('/v1',{cache:'no-store'})).json();
 $('id').textContent=a.id.slice(-6);$('status').textContent=statusMap[a.status]||a.status;online=true;
 let t=$('to'),list=['SELF','ALL',...a.peers],old=t.value;
 if(!list.includes(old))list.push(old);
 if(t.dataset.list!==list.join()){t.dataset.list=list.join();t.replaceChildren(...list.map(v=>new Option(v==='SELF'?'本机':v==='ALL'?'广播':v,v)));t.value=old}
 let key=JSON.stringify(a.rx);
 if(last!==key){
 let frag=document.createDocumentFragment(),ok=true;
 for(let [src,num,body,url] of a.rx){
  let box=document.createElement('article'),name=document.createElement('small');name.textContent=src==='SELF'?'本机':src;box.append(name);
  if(url){let pic=document.createElement('canvas');pic.width=152;pic.height=80;try{
   let res=await fetch(url,{cache:'no-store'}),buf=new Uint8Array(await res.arrayBuffer());if(!res.ok||buf.length!==1520)throw Error();show(pic,buf);box.append(pic)
  }catch{ok=false;box.append(' · 加载中')}}
  else{let p=document.createElement('p');p.textContent=body;box.append(p)}frag.append(box)
 }
 $('log').replaceChildren(frag);if(ok)last=key
 }
 }catch{online=false;$('status').textContent='已断开'}finally{loading=false;check()}
}
$('send').onclick=async()=>{
 if(busy||$('send').disabled)return;
 let dst=$('to').value,body=ink?dst+'\n'+Array.from(pack(),x=>x.toString(16).padStart(2,'0')).join(''):JSON.stringify(['SPF1','send',0,dst,$('msg').value]);
 busy=true;$('msg').readOnly=true;check();$('note').textContent='发送中';
 try{let r=await fetch(ink?'/ink':'/v1',{method:'POST',headers:{'Content-Type':ink?'text/plain':'application/json'},body});
 if(!r.ok)throw Error();$('note').textContent='已提交';if(!ink)$('msg').value=''
 }catch{$('note').textContent='未发送，请重试'}finally{busy=false;$('msg').readOnly=false;check();setTimeout(refresh,380)}
};
check();refresh();setInterval(refresh,2400)
</script></html>
)WEB";
bool live(const Peer& p){return *p.addr&&millis()-p.at<18000;}
static uint8_t qr[33][5];
static int qrN;
void captureQR(esp_qrcode_handle_t code){
 int n=esp_qrcode_get_size(code);if(n<21||n>33)return;
 qrN=n;memset(qr,0,sizeof qr);
 for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(esp_qrcode_get_module(code,x,y))qr[y][x/8]|=128>>(x%8);
}
void joinQR(){
 char text[80];snprintf(text,sizeof text,"WIFI:T:WPA;S:%s;P:%s;;",ssid,pwd);
 esp_qrcode_config_t cfg=ESP_QRCODE_CONFIG_DEFAULT();
 cfg.display_func=captureQR;cfg.max_qrcode_version=4;cfg.qrcode_ecc_level=ESP_QRCODE_ECC_MED;
 qrN=0;if(esp_qrcode_generate(&cfg,text)!=ESP_OK)qrN=0;
}
void endPhone(){Portal::stop();qrN=0;server.stop();WiFi.softAPdisconnect(false);WiFi.mode(WIFI_STA);esp_wifi_set_channel(1,WIFI_SECOND_CHAN_NONE);phone=false;memset(pwd,0,sizeof pwd);if(page==Mobile)page=Desk;}
void startPhone(){
 if(phone){page=Mobile;return;}
 static bool ready=false;
 if(!ready){
  server.on("/favicon.ico",HTTP_GET,[]{server.send(204);});
  server.on("/",HTTP_GET,[]{if(!Portal::local()){Portal::redirect();return;}server.send_P(200,"text/html; charset=utf-8",html);});
  server.on("/ink",HTTP_GET,[]{
   if(!Portal::local()){Portal::redirect();return;}
   String src=server.arg("src"),id=server.arg("id");
   for(int i=0;i<count;i++)if(mail[i].pic&&src==mail[i].from&&id==String(mail[i].seq)){
    server.sendHeader("Cache-Control","no-store");server.setContentLength(1520);
    server.send(200,"application/octet-stream","");server.sendContent((const char*)mail[i].pic,1520);return;
   }
   server.send(404);
  });
  server.on("/ink",HTTP_POST,[]{
   if(!Portal::local()){Portal::redirect();return;}
   if(!on||tries||txPart>=0){server.send(409);return;}
   String a=server.arg("plain");int p=a.indexOf('\n');
   if((p!=3&&p!=4&&p!=12)||a.length()!=p+3041||strlen(a.c_str())!=a.length()){server.send(400);return;}
   String to=a.substring(0,p);uint8_t addr[6];
   if(to!="SELF"&&to!="ALL"&&(!macOf(to.c_str(),addr)||to==me)){server.send(400);return;}
   if(!txPic)txPic=(uint8_t*)malloc(1520);
   if(!txPic){server.send(503);return;}
   auto nib=[](char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?10+c-'a':-1;};
   bool any=false;
   for(int i=0;i<1520;i++){
    int h=nib(a[p+1+i*2]),l=nib(a[p+2+i*2]);
    if(h<0||l<0){server.send(400);return;}
    txPic[i]=16*h+l;any|=txPic[i]!=0;
   }
   server.send(!any?400:queueInk(to.c_str())?202:503,"text/plain","OK");
  });
  server.on("/v1",HTTP_GET,[]{
   if(!Portal::local()){Portal::redirect();return;}
   String j="{\"id\":\"";j+=me;j+="\",\"status\":\"";j+=status;j+="\",\"peers\":[";
   bool sep=false;for(auto &p:peers)if(live(p)){if(sep)j+=",";j+=quote(p.addr);sep=true;}
   j+="],\"rx\":[";for(int i=0;i<count;i++){if(i)j+=",";j+="[";j+=quote(mail[i].from);j+=",";j+=String(mail[i].seq);j+=",";j+=quote(mail[i].body);if(mail[i].pic){j+=",\"/ink?src=";j+=mail[i].from;j+="&id=";j+=String(mail[i].seq);j+="\"";}j+="]";}
   server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",j+"]}");
  });
  server.on("/v1",HTTP_POST,[]{
   if(!Portal::local()){Portal::redirect();return;}
   String a=server.arg("plain");
   bool ok=a.length()<=250&&strlen(a.c_str())==a.length()&&packet(a.c_str(),nullptr);
   server.send(ok?202:400,"application/json",ok?"{\"ok\":true}":"{\"ok\":false}");
  });ready=true;
 }
 snprintf(ssid,sizeof ssid,"SPF-I-%s",me+6);snprintf(pwd,sizeof pwd,"%08X%04X",esp_random(),esp_random()&65535);
 if(!WiFi.softAP(ssid,pwd,1,false,1)){status="AP FAIL";WiFi.mode(WIFI_STA);return;}
 joinQR();Portal::start();server.begin();phone=true;page=Mobile;expiry=millis()+300000;
}
