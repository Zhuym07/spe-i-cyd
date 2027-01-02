// GPL-3.0-only. Original SPF-I code by Zhuym07 / CkarFly. See TERMS.md for GPL 7(b), 7(c).
import {ESPLoader, Transport} from '@espressif/esptool-js';
const $=s=>document.querySelector(s), status=$('#status'), btn=$('#connect'), cancel=$('#cancel'), meter=$('progress');
const language=$('#language');
let english=false;
try { english=localStorage.getItem('spfLanguage')==='en' } catch {}
const lang=new URLSearchParams(location.search).get('lang');
if(lang==='en'||lang==='zh')english=lang==='en';
const tr=(zh,en)=>english?en:zh;
if(english){
 document.documentElement.lang='en';
 document.title='SPF-I Foundation Communicator | ESP32 CYD firmware and web flasher';
 for(const el of document.querySelectorAll('[data-en]'))el.textContent=el.dataset.en;
 $('.tabs').setAttribute('aria-label','Screen previews');
 $('#preview').alt='Vertin in standby';
}
language.hidden=false;
language.textContent=tr('English','中文');
language.onclick=()=>{
 if(busy||ready)return;
 const next=tr('en','zh'), url=new URL(location.href);
 try {localStorage.setItem('spfLanguage',next)} catch {}
 url.searchParams.set('lang',next);
 location.replace(url.href);
};
const radios=[...document.querySelectorAll('[name=mode]')];
const tabs=[...document.querySelectorAll('.tabs button')];
for(const tab of tabs)tab.onclick=()=>{
 for(const other of tabs)other.setAttribute('aria-pressed',String(other===tab));
 $('#preview').src='/img/'+tab.dataset.img;
 $('#preview').alt=tab.textContent+tr('画面预览',' preview');
};
let updateRec=false,migrating=false,loader,transport,ready=false,busy=false,timer,bytes,manifest;
const upgrade=()=>radios[0].checked;
const say=t=>status.textContent=t;
// A reload may restore a previously selected full install. Keep the warning in sync.
if(!upgrade())$('#warning').textContent=tr('将覆盖设备固件、校准、PIN 和板上阅读进度。请先备份。TF 卡文件不受影响。','Back up first. This replaces the firmware, calibration, PIN and on-board reading progress. Card files are unaffected.');
for(const r of radios)r.onchange=()=>{
 $('#warning').textContent=upgrade()?tr('仅适用于已安装 SPF-I 的设备。老版本需迁移，请先导出机内画廊。','Only for devices already running SPF-I. Export your gallery before migration.'):tr('将覆盖原固件、触摸校准、PIN 和板上阅读进度，请先备份。TF 卡文件不受影响。','Back up first. This replaces the firmware, calibration, PIN and on-board reading progress. Card files are unaffected.');
 say(tr('等待连接。','Waiting for connection.'));
};
function lock(v){language.disabled=v||ready;busy=v;btn.disabled=v;cancel.disabled=v;for(const r of radios)r.disabled=v||ready}
async function release(){
 clearTimeout(timer);
 if(loader?.chip)try{await loader.after('hard_reset')}catch{}
 if(transport)try{await transport.disconnect()}catch{}
 ready=false;loader=transport=null;cancel.hidden=true;btn.textContent=tr('连接设备','Connect device');lock(false);
}
cancel.onclick=async()=>{lock(true);await release();say(tr('已断开，未写入。','Disconnected. Nothing written.'))};
class FirmwareError extends Error {}
async function download(name,format){
 const url=new URL('/firmware/'+name,location.origin);
 url.search=new URL(import.meta.url).search;
 for(let attempt=0;attempt<2;attempt++){
  if(attempt){
   say(tr('正在重新下载 ','Retrying ')+name+'…');
   url.searchParams.set('retry',Date.now());
  }
  const controller=new AbortController();
  const timeout=setTimeout(()=>controller.abort(),30000);
  let reason=tr('网络请求失败','Network error');
  try{
   const r=await fetch(url,{cache:'no-store',signal:controller.signal});
   if(!r.ok)reason='HTTP '+r.status;
   else if(r.headers.get('content-type')?.includes('text/html'))reason=tr('返回了网页','Received HTML');
   else return await r[format]();
  }catch(err){
   if(err.name==='AbortError')reason=tr('下载超时','Download timed out');
   if(err.name==='SyntaxError')reason=tr('清单格式错误','Invalid manifest');
  }finally{clearTimeout(timeout)}
  if(attempt)throw new FirmwareError(name+tr(' 下载失败（',' download failed (')+reason+tr('）。请刷新本页后重试，尚未打开串口。','). Reload and retry. Serial port not opened.'));
 }
}
async function load(){
 manifest=await download('v19.json','json');
 if(manifest?.version!=='19.1.1')throw new FirmwareError(tr('固件清单版本不符，请刷新本页。','Manifest version mismatch. Reload the page.'));
 bytes=new Uint8Array(await download('spf-i-v19.bin','arrayBuffer'));
 const sha=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)),n=>n.toString(16).padStart(2,'0')).join('');
 if(sha!==manifest.sha256||bytes.length!==manifest.size||bytes[65536]!==233||!Number.isInteger(manifest.appSize)||manifest.appSize<1024||manifest.appSize>0x2a0000||bytes[0x2b0000]!==233||bytes.length>0x3b8000)throw new FirmwareError(tr('固件校验失败，已停止。请刷新本页后重试。','Firmware verification failed. Reload and retry.'));
}
async function identify(){
 meter.hidden=true;
 const port=await navigator.serial.requestPort();
 say(tr('正在下载并校验固件…','Downloading and checking firmware…'));
 await load();
 say(tr('固件已校验，正在连接串口…','Firmware verified. Opening port…'));
 transport=new Transport(port,false);
 loader=new ESPLoader({transport,baudrate:460800,terminal:{write(){},writeLine(){},clean(){}}});
 await loader.main();
 if(loader.chip.CHIP_NAME!=='ESP32'||loader.secureDownloadMode||!loader.IS_STUB)throw Error(tr('仅支持普通经典 ESP32。','Classic ESP32 only.'));
 if(await loader.detectFlashSize()!=='4MB')throw Error(tr('需要 4 MB 闪存。','4 MB flash required.'));
 migrating=false;updateRec=false;
 if(upgrade()){
  const layout=await loader.flashMd5sum(0x8000,3072);
  if(layout===manifest.partition){
   if(await loader.flashMd5sum(0x2b0000,bytes.length-0x2b0000)!==manifest.recovery){
    // Only the original published V19 REC is eligible for this in-place migration.
    updateRec=await loader.flashMd5sum(0x2b0000,1047184)==='f7037e3a20627e47dbb5799976629ead';
    if(!updateRec)throw Error(tr('恢复程序不匹配，请先备份。','Recovery mismatch. Back up before reinstalling.'));
   }
  }else if(['70007348574201233bc0cb17155e9d12','9e35327b3b119b2b993cf3ba8777479e'].includes(layout)){
   migrating=true;
  }else throw Error(tr('分区表不匹配。已停止写入。','Partition mismatch. Stopped.'));
 }
 ready=true;cancel.hidden=false;
 btn.textContent=upgrade()?tr('确认升级','Confirm upgrade'):tr('确认覆盖并安装','Confirm overwrite and install');
 say(tr('ESP32 · 4 MB 已连接。请核对板背为 ESP32-2432S028R，确认后再写入。','ESP32 · 4 MB connected. Confirm ESP32-2432S028R on the board before writing.'));
 if(updateRec){
  btn.textContent=tr('确认升级并更新恢复程序','Upgrade and update recovery');
  say(tr('将更新主程序和恢复程序，启用 OTA 备用站。保留画廊和设置，写入期间请勿断电。','Updates app and recovery for OTA fallback. Keeps gallery and settings. Keep power connected.'));
 }
 if(migrating){
  btn.textContent=tr('已导出画廊，确认迁移','Gallery backed up · migrate');
  say(tr('仅限已安装 SPF-I 的板子。将重写引导、分区和恢复程序，旧画廊会丢失。保留校准和 PIN。请先导出作品并保持供电。','SPF-I only. This rewrites bootloader, partitions and recovery. Old drawings will be lost. Calibration and PIN stay. Export art first. Keep power connected.'));
 }
 timer=setTimeout(()=>cancel.click(),90000);
}
async function write(){
 clearTimeout(timer);
 const parts=migrating?
  [[0,0x9000,manifest.head],[0xe000,bytes.length,manifest.tail]]:
  upgrade()?[[0x10000,0x10000+manifest.appSize,manifest.app]]:[[0,bytes.length,manifest.full]];
 if(upgrade()&&updateRec)parts.push([0x2b0000,bytes.length,manifest.recovery]);
 const fileArray=parts.map(([address,end])=>({address,data:bytes.slice(address,end)}));
 meter.value=0;meter.hidden=false;
 say(tr('开始写入，请勿断开 USB。','Writing. Keep USB connected.'));
 await loader.writeFlash({fileArray,flashSize:'keep',flashFreq:'keep',flashMode:'keep',eraseAll:false,compress:true,reportProgress:(_,n,total)=>{
  meter.value=Math.min(99,Math.floor(100*n/total));say(tr('写入 ','Writing ')+meter.value+tr('% · 请勿断开 USB','% · Keep USB connected'));
 }});
 say(tr('正在核对闪存…','Verifying flash…'));
 for(const [start,end,digest] of parts)if(await loader.flashMd5sum(start,end-start)!==digest)throw Error(tr('回读校验失败，请重新写入。','Readback failed. Flash again.'));
 meter.value=100;await release();say(tr('写入及校验完成。若未自动启动，请按 EN。','Write verified. Press EN if the device does not start.'));
}
btn.onclick=async()=>{
 if(busy)return;
 const writing=ready;lock(true);
 try{if(writing)await write();else await identify()}
 catch(e){
  await release();
  if(e instanceof FirmwareError)say(tr('未写入。','Nothing written. ')+e.message);
  else say(e.name==='NotFoundError'?tr('已取消选择。','Selection canceled.'):(writing?tr('写入未完成。','Write incomplete. '):tr('未写入。','Nothing written. '))+(e.message||tr('连接失败','Connection failed'))+(e.name==='NetworkError'?tr(' 请检查数据线和串口占用。',' Check the cable and close other serial tools.'):''));
 }finally{lock(false)}
};
window.addEventListener('beforeunload',e=>{if(busy&&ready){e.preventDefault();e.returnValue=''}});
if(window.isSecureContext&&navigator.serial){btn.disabled=false;say(tr('等待连接 · 选择串口后不会立即写入。','Ready. Selecting a port will not start writing.'))}
else say(tr('此浏览器未提供 Web Serial。请用电脑上的 Chrome 或 Edge 打开 HTTPS 页面，也可直接下载固件。','Web Serial unavailable. Open this HTTPS page in desktop Chrome or Edge, or download the firmware.'));
