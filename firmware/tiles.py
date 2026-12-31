# Run after draw_ui.py on Windows with Pillow to update the tools menu.
from PIL import Image,ImageFont,ImageDraw
from pathlib import Path
root=Path(__file__).parent
def text(x,y,s,n=16,col=1,mono=False,anchor='lt'):
 d.text((x,y),s,font=ImageFont.truetype('C:/Windows/Fonts/'+('consolab.ttf' if mono else 'simsun.ttc'),n),anchor=anchor,fill=col)
def line(*p,w=2):d.line(p,fill=1,width=w,joint='curve')
def box(x,y,w,h,b=2):d.rectangle((x,y,x+w-1,y+h-1),outline=1,width=b)
def page(title,tag):
 global im,d
 im=Image.new('1',(320,240));d=ImageDraw.Draw(im);d.fontmode='1'
 d.rectangle((9,9,310,34),fill=1);text(16,14,title,16,0);text(148,15,tag,16,0,True)
 for j in range(4):d.rectangle((281+6*j,26-4*j,284+6*j,29),fill=0)
 line((10,207),(309,207))
def icon(i,x,y,z=1):
 def p(*a):line(*[(x+u*z,y+v*z) for u,v in a],w=2*z)
 def r(a,b,c,e):box(x+z*a,y+z*b,c*z,e*z,2*z)
 if i==0:
  r(0,1,28,21);p((3,12),(7,12),(10,6),(14,17),(18,9),(21,12),(24,12));p((14,22),(14,26));p((8,26),(20,26))
 if i==1:
  r(6,0,16,9);r(0,8,28,13);r(5,16,18,12);p((9,20),(18,20));p((9,23),(16,23));p((21,12),(24,12))
 if i==2:
  p((14,9),(14,26));p((9,26),(19,26));r(12,8,5,5)
  for side in [-1,1]:
   for a in [6,11]:p((14+side*(a-3),11-a+1),(14+side*a,8),(14+side*a,14),(14+side*(a-3),11+a-1))
 if i==3:
  p((0,14),(3,9),(8,5),(14,4),(20,5),(25,9),(28,14),(0,14));p((14,1),(14,4));p((14,14),(14,24),(11,27),(8,25),(8,23))
  for a in [2,21,26]:p((a,18),(a-1,22))
 if i==4:
  r(0,4,28,21);r(4,9,7,7);p((3,21),(5,18),(10,18),(12,21));p((15,10),(23,10));p((15,14),(23,14));p((15,18),(20,18))
 if i==5:
  p((4,1),(18,1),(24,7),(24,26),(4,26),(4,1));p((18,1),(18,8),(24,8))
  for j in (12,16,20):p((8,j),(19 if j!=20 else 15,j))
 if i==6:
  r(1,6,26,20);p((8,6),(8,1),(19,1),(19,6));p((2,14),(26,14));r(11,12,6,6)
 if i==7:
  p((2,23),(5,14),(19,0),(26,7),(12,21),(2,23));p((5,14),(12,21));p((16,4),(22,10));p((2,26),(26,26))
pages=[]
page('工具','TOOLS / 03')
for j,(a,b) in enumerate([('神秘术监测','ARC'),('打印终端','PRINT')]):
 x=84+151*j;icon(j,x-28,59,2);text(x,137,a,20,anchor='mt');text(x,169,b,16,1,True,'mt')
line((159,48),(159,194),w=1);text(15,215,'点选工具');pages.append(im)
page('打印终端','PRINT / 06')
for j,(a,b) in enumerate([('通讯记录','SIGNAL'),('暴雨预警','STORM'),('纪念凭条','PASS'),('涂鸦打印','SKETCH'),('文本打印','TEXT'),('打印机设置','DEVICE')]):
 x=21+151*(j%2);y=39+55*(j//2);icon([2,3,4,7,5,1][j],x,y+13);text(x+39,y+8,a,18);text(x+40,y+31,b,14,1,True)
line((159,43),(159,200),w=1);line((12,93),(307,93),w=1);line((12,148),(307,148),w=1);pages.append(im)
page('打印终端','PRINT / 06');pages.append(im)
p=root/'src/pages.h'
s=p.read_text();a,b=s.split('{',1);v=bytearray(map(int,b.split('}')[0].strip().strip(',').split(',')))
im=Image.frombytes('1',(320,240),bytes(v[:9600]));d=ImageDraw.Draw(im);d.fontmode='1'
d.rectangle((16,107,266,134),fill=0);text(62,111,'工具',20);icon(6,21,107)
v[:9600]=im.tobytes()
p.write_text(a+'{\n'+'\n'.join(','.join(map(str,v[i:i+40]))+',' for i in range(0,len(v),40))+'\n};\n')
with (root/'src/tiles.h').open('w') as f:
 print('static const uint8_t tiles[][9600]={',file=f)
 for page in pages:
  v=page.tobytes();print('{',file=f)
  for i in range(0,len(v),40):print(','.join(map(str,v[i:i+40]))+',',file=f)
  print('},',file=f)
 print('};',file=f)
