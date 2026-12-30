# Pixel pages for the 320 x 240 screen. Pillow on Windows.
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
import runpy
root=Path(__file__).parent
sprite=runpy.run_path(str(root/'draw_classic.py'))['scene'](31).crop((4,10,40,47)).resize((72,74),0)
pages=[]
def txt(x,y,s,size=16,c=1,mono=False):
 f=ImageFont.truetype('C:/Windows/Fonts/'+('consolab.ttf' if mono else 'simsun.ttc'),size)
 d.text((x,y),s,font=f,fill=c,anchor='lt')
def box(x,y,w,h,c=1):d.rectangle((x,y,x+w-1,y+h-1),fill=c)
def page(title,tag,foot):
 global im,d
 im=Image.new('1',(320,240));pages.append(im);d=ImageDraw.Draw(im);d.fontmode='1'
 box(9,9,302,26);txt(16,14,title,16,0);txt(148,15,tag,16,0,True)
 for j in range(4):box(281+j*6,26-4*j,4,4+j*4,0)
 box(10,207,300,2);txt(15,215,foot)
def item(j,title,icon):
 y=40+j*33
 box(12,y+30,296,1)
 x=23;y+=4
 txt(62,y+1,title,20)
 txt(282,y+3,'>',16,1,True)
 def r(a,b,w,h):d.rectangle((x+a,y+b,x+a+w,y+b+h),outline=1,width=2)
 def l(*args):d.line([(x+a,y+b) for a,b in args],1,2)
 if icon==0:
  r(0,1,24,18);l((9,5),(15,10),(9,15),(9,5))
 if icon==1:r(0,2,24,16);l((0,2),(12,12),(24,2))
 if icon==2:l((0,11),(5,11),(8,2),(12,19),(16,7),(20,11),(24,11))
 if icon==3:r(0,1,24,18);r(4,5,4,4);l((4,15),(6,11),(9,15));l((13,7),(20,7));l((13,12),(20,12))
 if icon==4:
  for a,b in [(3,6),(10,16),(17,10)]:l((0,a),(24,a));r(b,a-2,4,4)
page('基金会联络器','SPF-I  /  01','点选功能')
for j,title in enumerate(['动画档案','收件箱','神秘术监测','身份凭证','设置']):item(j,title,j)
page('动画档案','PLAY  /  02','单击拍照模式 长按退出')
for j,title in enumerate(['联络器来电','暴雨将至','维尔汀待机']):item(j,title,0)
def repeat_row(enabled):
 box(12,139,296,64,0)
 box(23,149,23,13);box(25,151,19,9,0)
 box(22,147,8,5,0);box(39,159,8,5,0)
 for i in range(5):
  box(36+i,145+i,1,9-2*i);box(32-i,157+i,1,9-2*i)
 txt(62,144,'持续模式',20)
 txt(221,146,'开' if enabled else '关',16)
 box(250,146,44,17);box(252,148,40,13,0);box(274 if enabled else 254,150,16,9)
 box(12,169,296,1)
 txt(22,179,'循环播放所选动画' if enabled else '播放结束后回到待机',16)
repeat_row(False)
page('神秘术监测','ARC   /  03','轻点重置基线')
txt(18,49,'环境光响应',16);txt(198,49,'波动强度',16)
for x in range(18,306,12):
 for y in range(80,173,12):box(x,y,2,2)
txt(18,181,'遮挡感光窗，观察曲线变化',16)
page('基金会通行证','ID    /  04','ST. PAVLOV')
d.rectangle((19,52,115,163),outline=1,width=2)
im.paste(sprite,(32,65));txt(34,140,'VERTIN',18,1,True)
txt(135,58,'维尔汀',24);txt(136,100,'职称   司辰',18);txt(136,136,'权限   外勤',18)
for i in range(94):box(21+i*3,177,1+(i%7 in [0,2,3]),16 if i%4 else 20)
for sound in [True,False]:
 page('设置','SET   /  05','返回待机')
 for j,title in enumerate(['提示音       '+('开' if sound else '关'),'随机事件','触摸校准','操作说明','背光与绿调']):item(j,title,[4,2,3,1,4][j])
page('操作说明','HELP  /  06','右下角返回上级')
for j,t in enumerate(['点礼帽或人物   互动','单击拍照模式   双击重播','左右滑动       切换动画','向上滑动       主菜单','待机按住三秒   校准']):txt(18,49+j*31,t,16)
for note in ['依次轻按十字中心','请再按中央十字','位置偏差较大，请重试','保存失败，请重试']:
 im=Image.new('1',(320,240));pages.append(im);d=ImageDraw.Draw(im);d.fontmode='1'
 box(85,52,150,24);txt(128,56,'触摸校准',16,0)
 txt(160-len(note)*8,154,note)
 txt(96,178,'按下后抬起手指')
page('背光与绿调','LCD   /  07','恢复默认')
for y,label in [(48,'背光亮度'),(107,'绿调强度')]:
 txt(16,y+12,label,20)
 for i in range(5):
  x=108+i*40
  d.rectangle((x,y,x+34,y+42),outline=1,width=2)
  txt(x+12,y+12,str(i+1),18,1,True)
txt(17,171,'预览',16)
box(59,167,244,26)
box(61,169,240,22,0)
im=pages[1].copy();d=ImageDraw.Draw(im);d.fontmode='1';repeat_row(True);pages.append(im)
raw=b''.join(p.tobytes() for p in pages)
assert len(raw)==13*9600
(root/'src/pages.h').write_text('static const uint8_t pages[] = {\n'+'\n'.join(','.join(map(str,raw[i:i+40]))+',' for i in range(0,len(raw),40))+'\n};\n')
sheet=Image.new('RGB',(980,495),'#152319')
for i,j in enumerate([0,1,3,4,6,2]):
 im=pages[j].copy();d=ImageDraw.Draw(im)
 if j==2:
  import math
  d.line([(x,122+int(32*math.sin(x*.13)*math.cos(x*.027))) for x in range(16,305)],1,2)
  box(124,53,53,8)
 sheet.paste(Image.composite(Image.new('RGB',im.size,(13,36,22)),Image.new('RGB',im.size,(167,226,88)),im),(5+325*(i%3),5+245*(i//3)))
sheet.save(root/'interactions.png')
