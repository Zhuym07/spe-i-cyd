import {chromium} from 'playwright'
import fs from 'node:fs'
import assert from 'node:assert/strict'
const html=fs.readFileSync('firmware/src/mobile20.h','utf8').split('R"WEB(')[1].split(')WEB"')[0]
const browser=await chromium.launch(process.env.BROWSER==='chromium'?{}:{channel:'chrome'})
try{
 for(const colorScheme of ['light','dark']){
  const page=await browser.newPage({colorScheme,viewport:{width:360,height:740},isMobile:true,hasTouch:true})
  let sent
  await page.route('http://192.168.4.1/**',route=>{
   const req=route.request(),path=new URL(req.url()).pathname
   if(path==='/')return route.fulfill({contentType:'text/html;charset=utf-8',body:html})
   if(path==='/v1')return route.fulfill({json:{id:'TEST',status:'READY',peers:[],rx:[['SELF',1,'','/sample']]}})
   if(path==='/sample')return route.fulfill({body:Buffer.concat([Buffer.from([128]),Buffer.alloc(1519)])})
   if(path==='/ink'){sent=req.postData();return route.fulfill({status:202,body:'OK'})}
   return route.abort()
  })
  await page.goto('http://192.168.4.1/')
  await page.waitForSelector('article canvas')
  const color=(selector,x,y)=>page.locator(selector).evaluate((el,[x,y])=>Array.from(el.getContext('2d').getImageData(x,y,1,1).data),[x,y])
  const paper=[228,241,189,255],ink=[17,43,26,255]
  assert.deepEqual(await color('article canvas',0,0),ink)
  assert.deepEqual(await color('article canvas',1,0),paper)
  const pad=page.locator('#pad'),send=page.locator('#send')
  assert(await send.isDisabled())
  const tap=()=>pad.tap({position:{x:82,y:42}})
  await tap()
  const pixels=()=>page.evaluate(()=>Array.from(pack()))
  const drawn=await pixels()
  assert.equal(drawn.filter(Boolean).length,1)
  await page.locator('#erase').tap()
  await tap()
  assert(!(await pixels()).some(Boolean))
  await page.locator('#undo').tap()
  assert.deepEqual(await pixels(),drawn)
  await send.tap()
  await page.waitForFunction(()=>document.getElementById('note').textContent==='已提交')
  assert.equal(sent,'SELF\n'+Buffer.from(drawn).toString('hex'))
  await page.locator('#clear').tap()
  assert(await send.isDisabled())
  assert.deepEqual(await color('#pad',0,0),paper)
  console.log(colorScheme,'phone canvas, erase, undo, send, clear and received image OK')
  await page.close()
 }
}finally{await browser.close()}
