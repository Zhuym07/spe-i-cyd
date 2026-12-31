// GPL-3.0-only. Original SPF-I code by Zhuym07 / CkarFly. See TERMS.md for GPL 7(b), 7(c).
import {ESPLoader, Transport} from '@espressif/esptool-js';
const $=s=>document.querySelector(s), status=$('#status'), btn=$('#connect'), cancel=$('#cancel'), meter=$('progress');
const radios=[...document.querySelectorAll('[name=mode]')];
const tabs=[...document.querySelectorAll('.tabs button')];
for(const tab of tabs)tab.onclick=()=>{
 for(const other of tabs)other.setAttribute('aria-pressed',String(other===tab));
 $('#preview').src='/img/'+tab.dataset.img;
 $('#preview').alt=tab.textContent+'画面预览';
};
let loader,transport,ready=false,busy=false,timer,bytes,manifest;
const upgrade=()=>radios[0].checked;
const say=t=>status.textContent=t;
for(const r of radios)r.onchange=()=>{
 $('#warning').textContent=upgrade()?'仅适用于已安装 SPF-I 的设备。分区匹配后只更新应用。':'将覆盖原固件、触摸校准、PIN 和板上阅读进度，请先备份。TF 卡文件不受影响。';
 say('等待连接。');
};
function lock(v){busy=v;btn.disabled=v;cancel.disabled=v;for(const r of radios)r.disabled=v||ready}
async function release(){
 clearTimeout(timer);
 if(loader?.chip)try{await loader.after('hard_reset')}catch{}
 if(transport)try{await transport.disconnect()}catch{}
 ready=false;loader=transport=null;cancel.hidden=true;btn.textContent='连接设备';lock(false);
}
cancel.onclick=async()=>{lock(true);await release();say('已断开，未写入。')};
class FirmwareError extends Error {}
async function download(name,format){
 const url=new URL('/firmware/'+name,location.origin);
 url.search=new URL(import.meta.url).search;
 for(let attempt=0;attempt<2;attempt++){
  if(attempt){
   say('正在重新下载 '+name+'…');
   url.searchParams.set('retry',Date.now());
  }
  const controller=new AbortController();
  const timeout=setTimeout(()=>controller.abort(),30000);
  let reason='网络请求失败';
  try{
   const r=await fetch(url,{cache:'no-store',signal:controller.signal});
   if(!r.ok)reason='HTTP '+r.status;
   else if(r.headers.get('content-type')?.includes('text/html'))reason='返回了网页';
   else return await r[format]();
  }catch(err){
   if(err.name==='AbortError')reason='下载超时';
   if(err.name==='SyntaxError')reason='清单格式错误';
  }finally{clearTimeout(timeout)}
  if(attempt)throw new FirmwareError(name+' 下载失败（'+reason+'）。请刷新本页后重试，尚未打开串口。');
 }
}
async function load(){
 manifest=await download('v18-beta.json','json');
 if(manifest?.version!=='18.0.0-beta')throw new FirmwareError('固件清单版本不符，请刷新本页。');
 bytes=new Uint8Array(await download('spf-i-v18-beta.bin','arrayBuffer'));
 const sha=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)),n=>n.toString(16).padStart(2,'0')).join('');
 if(sha!==manifest.sha256||bytes.length!==manifest.size||bytes[65536]!==233)throw new FirmwareError('固件校验失败，已停止。请刷新本页后重试。');
}
async function identify(){
 meter.hidden=true;
 const port=await navigator.serial.requestPort();
 say('正在下载并校验固件…');
 await load();
 say('固件已校验，正在连接串口…');
 transport=new Transport(port,false);
 loader=new ESPLoader({transport,baudrate:460800,terminal:{write(){},writeLine(){},clean(){}}});
 await loader.main();
 if(loader.chip.CHIP_NAME!=='ESP32'||loader.secureDownloadMode||!loader.IS_STUB)throw Error('仅支持普通经典 ESP32。');
 if(await loader.detectFlashSize()!=='4MB')throw Error('需要 4 MB 闪存。');
 if(upgrade()&&await loader.flashMd5sum(0x8000,3072)!==manifest.partition)
  throw Error('分区表不匹配。请先备份，再选择首次安装。');
 ready=true;cancel.hidden=false;
 btn.textContent=upgrade()?'确认升级':'确认覆盖并安装';
 say('ESP32 · 4 MB 已连接。请核对板背为 ESP32-2432S028R，确认后再写入。');
 timer=setTimeout(()=>cancel.click(),90000);
}
async function write(){
 clearTimeout(timer);
 const address=upgrade()?65536:0,data=bytes.slice(address);
 meter.value=0;meter.hidden=false;
 say('开始写入，请勿断开 USB。');
 await loader.writeFlash({fileArray:[{data,address}],flashSize:'keep',flashFreq:'keep',flashMode:'keep',eraseAll:false,compress:true,reportProgress:(_,n,total)=>{
  meter.value=Math.min(99,Math.floor(100*n/total));say('写入 '+meter.value+'% · 请勿断开 USB');
 }});
 say('正在核对闪存…');
 if(await loader.flashMd5sum(address,data.length)!==(address?manifest.app:manifest.full))throw Error('回读校验失败，请重新写入。');
 meter.value=100;await release();say('写入及校验完成。若未自动启动，请按 EN。');
}
btn.onclick=async()=>{
 if(busy)return;
 const writing=ready;lock(true);
 try{if(writing)await write();else await identify()}
 catch(e){
  await release();
  if(e instanceof FirmwareError)say('未写入。'+e.message);
  else say(e.name==='NotFoundError'?'已取消选择。':(writing?'写入未完成。':'未写入。')+(e.message||'连接失败')+(e.name==='NetworkError'?' 请检查数据线和串口占用。':''));
 }finally{lock(false)}
};
window.addEventListener('beforeunload',e=>{if(busy&&ready){e.preventDefault();e.returnValue=''}});
if(window.isSecureContext&&navigator.serial){btn.disabled=false;say('等待连接 · 选择串口后不会立即写入。')}
else say('此浏览器未提供 Web Serial。请用电脑上的 Chrome 或 Edge 打开 HTTPS 页面，也可直接下载固件。');
