import {chromium} from 'playwright';
import {createServer} from 'node:http';
import {readFile} from 'node:fs/promises';
import {strict as assert} from 'node:assert';
const server=createServer(async(req,res)=>{
 try{
 const pathname=req.url.split('?')[0];
 const path=pathname==='/'?'/index.html':pathname;
 if(path.includes('..'))throw Error();
 const data=await readFile('site'+path);
 res.setHeader('content-type',({html:'text/html',js:'text/javascript',css:'text/css',gif:'image/gif',png:'image/png',svg:'image/svg+xml'})[path.split('.').pop()]||'application/octet-stream');res.end(data);
 }catch{res.writeHead(404);res.end()}
});
server.listen(0,'127.0.0.1');
const browser=await chromium.launch({channel:process.env.BROWSER||'chrome',headless:true});
try{
 const page=await browser.newPage({viewport:{width:1200,height:630}});
 const errors=[];page.on('pageerror',e=>errors.push(e.message));
 await page.goto(process.argv[2]||'http://127.0.0.1:'+server.address().port);
 await page.waitForFunction(()=>!document.querySelector('output').textContent.includes('正在检查'));
 assert.equal(await page.locator('h1').count(),1);
 assert.equal(await page.locator('#about a[download]').getAttribute('href'),'/print/SPF-I_A4.pdf');
 assert.match(await page.locator('#about').innerText(),/Zhuym07 \/ CkarFly/);
 assert.equal((await readFile('site/print/SPF-I_A4.pdf')).subarray(0,5).toString(),'%PDF-');
 const og=await page.locator('[property="og:image"]').getAttribute('content');
 assert.equal(og,await page.locator('[name="twitter:image"]').getAttribute('content'));
 assert.deepEqual(await page.evaluate(async url=>{
  const im=new Image();im.src=new URL(url).pathname;await im.decode();
  return [im.naturalWidth,im.naturalHeight];
 },og),[1200,630]);
 for(const t of ['阅读','来电','待机']){
  await page.getByRole('button',{name:t}).click();
  await page.locator('#preview').evaluate(img=>img.decode());
 }
 await page.setViewportSize({width:375,height:812});
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 await page.locator('[value=full]').check();
 assert((await page.locator('#warning').textContent()).includes('覆盖'));
 await page.click('#language');
 await page.waitForSelector('html[lang="en"]');
 assert.equal(await page.locator('h1').innerText(),'Foundation Communicator');
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 await page.check('[value=full]');
 assert.match(await page.innerText('#warning'),/Back up/);
 await page.goto(new URL('/',page.url()).href);
 await page.waitForSelector('html[lang="en"]');
 await page.click('#language');
 await page.waitForSelector('html[lang="zh-CN"]');
 assert.deepEqual(errors,[]);
 console.log('desktop, mobile, previews, erase warning OK');
}finally{await browser.close();server.close()}
