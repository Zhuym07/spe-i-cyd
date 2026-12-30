// Render the share card from the same one-bit sprite used by the CYD.
import {chromium} from 'playwright';
import {readFile} from 'node:fs/promises';
const bytes=(await readFile('firmware/src/pocket.h','utf8')).split('{')[1].match(/\d+/g).map(Number);
const logo=await readFile('site/mark.svg','utf8');
const browser=await chromium.launch({channel:process.env.BROWSER||'chrome'});
try{
 const page=await browser.newPage({viewport:{width:1200,height:630},deviceScaleFactor:2});
 await page.setContent(`<!doctype html><meta charset=utf-8><style>
 *{box-sizing:border-box}html{background:#060c09}body{height:100vh;margin:0;overflow:hidden;background:radial-gradient(ellipse 440px 490px at 78% 44%,#354634,#060c09 96%);color:#ffffff;font-family:Consolas,monospace}
 body:before{content:"";position:absolute;inset:0;background:radial-gradient(#b6d7a329 0.8px,transparent 1px) 0 0/17px 17px;mask-image:linear-gradient(90deg,transparent 44%,#000 78%)}
 main{position:absolute;top:64px;left:68px}
 header{display:flex;align-items:center;gap:17px;letter-spacing:3px;color:#bee990;font:bold 19px Consolas,monospace}
 svg{width:36px;height:36px}
 h1{font:bold 164px/.98 Arial,sans-serif;letter-spacing:-3px;margin:69px 0 8px -7px}
 h2{font:bold 70px/1.35 'Microsoft YaHei',sans-serif;letter-spacing:2px;margin:0}
 p{font:bold 27px 'Microsoft YaHei',sans-serif;color:#e0eddc;letter-spacing:2px;margin:28px 0}
 footer{position:absolute;left:68px;bottom:58px;font-size:19px;letter-spacing:1px;color:#d2dfd3;display:flex;align-items:center;gap:16px}
 footer:before{content:'';display:block;width:67px;height:16px;background:repeating-linear-gradient(115deg,transparent 0 4px,#b6e38c 4px 8px)}
 article{position:absolute;width:520px;right:62px;top:89px;transform:rotate(-8deg);padding:21px 21px 0;border-radius:24px;border:3px solid #acaea8;box-shadow:0 3px 0 #9da099,0 9px 0 #676c67,0 16px #424941,0 17px 2px #202820,0 35px 44px #000b,inset 1px 1px 3px #fff,inset -2px -1px 4px #656859;background:linear-gradient(128deg,#f9f9ee,#bec0b7 35%,#eef0e9 65%,#9b9f97)}
 section{border-radius:10px;background:linear-gradient(135deg,#111214 15%,#454441 40%,#191a1c 69%,#515354);box-shadow:inset 3px 4px 3px #060805,inset -2px -2px 3px #d7dfd2,0 2px 1px white;padding:21px}
 canvas{width:100%;display:block;border-radius:4px;image-rendering:pixelated;outline:3px solid #131c13}
 aside{height:66px;display:flex;align-items:center;gap:16px;padding:0 8px;color:#494c45;font:bold 24px Georgia;letter-spacing:2px;text-shadow:0 1px white}
 i{flex:1;height:15px;background:repeating-linear-gradient(90deg,#3e403b 0 4px,#f6f7ed 4px 5px,transparent 5px 10px);border-radius:3px}
 b{height:18px;width:18px;border-radius:50%;background:radial-gradient(ellipse at 34% 28%,#ffdab5 5%,#e24c30 19%,#a21d0a 53%,#430f0b 88%);box-shadow:0 0 0 3px #96938a,0 1px 2px 4px #e6e6de}
 </style><main><header>${logo} ESP32 CYD　 /　 2.8″</header><h1>SPF-I</h1><h2>基金会联络器</h2><p>像素待机　·　离线阅读　·　网页刷写</p></main>
 <article><section><canvas width=160 height=120></canvas></section><aside>SPF-I<i></i><b></b></aside></article>
 <footer>github.com/Zhuym07/spf-i-cyd</footer>`);
 await page.evaluate(bits=>{
  const c=document.querySelector('canvas').getContext('2d');
  const g=c.createRadialGradient(78,50,35,80,60,110);
  g.addColorStop(0,'#c7f485');g.addColorStop(1,'#85b049');c.fillStyle=g;c.fillRect(0,0,160,120);
  const r=(x,y,w,h,col='#162c1a')=>{c.fillStyle=col;c.fillRect(x,y,w,h)};
  for(let y=1;y<120;y+=2)r(0,y,160,1,'#2030170b');
  for(let i=0;i<85;i++){
   let x=i*43%158,y=17+(i*59)%83;
   if((x>42&&x<133)&&y>21)continue;
   r(x,y,1,2+i%5,'#608338');r(x+1,y-2,1,2,'#608338');
  }
  r(6,12,148,1);r(6,5,12,5);r(7,6,10,3,'#b6ea70');r(18,6,1,3);
  for(let i=0;i<3;i++)r(8+3*i,6,2,3);
  for(let i=0;i<5;i++)r(140+3*i,9-i,2,i+1);
  for(let i=0;i<33;i++){
   const x=i*5,h=7+i*23%17;
   if(x>42&&x<117)continue;
   r(x,106-h,5,h,'#35512a');if(i%3==0)r(x+2,102-h,1,4);
   for(let j=3;j<h;j+=4)r(x+1,106-j,2,2,'#9ac95a');
  }
  r(0,106,160,14);for(let i=0;i<16;i++)r(10*i,111,5,1,'#7d9f49');
  for(let i=0;i<4096;i++)if(bits[i>>3]&(128>>(i&7))){
   const x=i%64,y=i>>6;r(29+Math.floor(1.6*x),14+Math.floor(y*1.6),Math.floor(1.6*(x+1))-Math.floor(1.6*x),Math.floor(1.6*(y+1))-Math.floor(1.6*y));
  }
 },bytes.slice(16*512,17*512));
 await page.screenshot({path:'site/img/spf-i-og.png',scale:'css'});
 await page.setViewportSize({width:1200,height:600});
 await page.addStyleTag({content:'article{transform:translateY(-15px) rotate(-8deg) scale(.94)}'});
 await page.screenshot({path:'site/img/github-cover.png',scale:'css'});
}finally{await browser.close()}

