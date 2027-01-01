// Run using the same UI as production, replacing the physical transport only.
import {chromium} from 'playwright';
import {readFile} from 'node:fs/promises';
import assert from 'node:assert/strict';
const browser=await chromium.launch({channel:process.env.BROWSER||'chrome'});
try{
const page=await browser.newPage();
const mock=`
class Transport {async disconnect(){}}
class ESPLoader {
 async main(){this.chip={CHIP_NAME:window.testChip||'ESP32'};this.IS_STUB=true}
 async detectFlashSize(){return '4MB'}
 async flashMd5sum(addr,len){
 if(addr===0x2b0000&&window.oldRec&&!window.writes.includes(addr)){
  return window.oldRec===1&&len===1047184?'f7037e3a20627e47dbb5799976629ead':'unknown';
 }return addr===32768?(window.bad?'wrong':window.legacy?'70007348574201233bc0cb17155e9d12':manifest.partition):addr===0x2b0000?manifest.recovery:addr===0xe000?manifest.tail:addr?manifest.app:window.legacy?manifest.head:manifest.full}
 async writeFlash(o){for(const f of o.fileArray){
 if(window.legacy&&!(f.address+f.data.length<=0x9000||f.address>=0xe000))throw Error('NVS overlap');
 if(f.address===65536&&f.data.length!==manifest.appSize)throw Error('App boundaries');
 if(f.address===0x2b0000&&f.address+f.data.length>0x3b8000)throw Error('Gallery overlap');
 window.writes.push(f.address);
}o.reportProgress(0,5,10)}
 async after(){}
}
`;
const src=(await readFile('tools/app.js','utf8')).replace(/^import .*;/m,mock);
await page.addInitScript(()=>{window.writes=[];Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>({})}})});
await page.route('https://test.invalid/**',async route=>{
 const u=new URL(route.request().url()).pathname;
 if(u==='/app.js')return route.fulfill({contentType:'text/javascript',body:src});
 await route.fulfill({path:'site'+(u==='/'?'/index.html':u)});
});
await page.goto('https://test.invalid/');
const press=async()=>{await page.click('#connect');await page.waitForFunction(()=>!document.querySelector('#connect').disabled)};
await page.evaluate(()=>window.testChip='ESP32-S3');await press();
assert.match(await page.locator('output').textContent(),/仅支持/);
await page.evaluate(()=>{window.testChip='ESP32';window.bad=true});await press();
assert.match(await page.locator('output').textContent(),/不匹配/);
await page.evaluate(()=>window.bad=false);await press();await page.click('#cancel');
assert.deepEqual(await page.evaluate(()=>window.writes),[]);
await press();await press();await page.check('[value=full]');await press();await press();
assert.deepEqual(await page.evaluate(()=>window.writes),[65536,0]);
let failed=0;
await page.route('**/firmware/v19.json*',r=>{failed++;return r.fulfill({status:404})});
await press();
assert.equal(failed,2);
assert.match(await page.locator('output').textContent(),/v19.json.*HTTP 404/);
assert.doesNotMatch(await page.locator('output').textContent(),/数据线/);
await page.unroute('**/firmware/v19.json*');
await page.route('**/spf-i-v19.bin',r=>r.fulfill({status:503}),{times:1});
await press();
assert.equal(await page.locator('#connect').textContent(),'确认覆盖并安装');
await page.click('#cancel');
assert.deepEqual(await page.evaluate(()=>window.writes),[65536,0]);
await page.route('**/spf-i-v19.bin',r=>r.fulfill({body:'corrupt'}));await press();
assert.match(await page.locator('output').textContent(),/校验失败/);
await page.unroute('**/spf-i-v19.bin');
await page.check('[value=upgrade]');
await page.evaluate(()=>{window.oldRec=2;window.writes=[]});await press();
assert.match(await page.innerText('output'),/恢复程序不匹配/);
await page.evaluate(()=>window.oldRec=1);await press();
assert.match(await page.innerText('#connect'),/更新恢复程序/);await press();
assert.deepEqual(await page.evaluate(()=>window.writes),[65536,0x2b0000]);
await page.evaluate(()=>{window.oldRec=0;window.writes=[]});
await page.evaluate(()=>window.legacy=true);await press();
assert.match(await page.innerText('#connect'),/迁移/);await press();
assert.deepEqual(await page.evaluate(()=>window.writes),[0,57344]);
await page.goto('https://test.invalid/?lang=en');
await press();
assert.equal(await page.innerText('#connect'),'Confirm upgrade');
assert(await page.isDisabled('#language'));
await press();
await page.check('[value=full]');
await press();
assert.match(await page.innerText('#connect'),/overwrite/);
await press();
assert.deepEqual(await page.evaluate(()=>window.writes),[65536,0]);
assert(await page.isEnabled('#language'));
console.log('wrong chip, partition mismatch, cancel, upgrade, install, corrupt image OK');
}finally{await browser.close()}
