"""SPF-I pocket sprites. 64x64, one bit per pixel."""
from PIL import Image,ImageDraw
from pathlib import Path
import runpy
root=Path(__file__).parent
hat=runpy.run_path(str(root/'draw_classic.py'))['hat']
def pose(k):
 im=Image.new('1',(64,64));d=ImageDraw.Draw(im)
 def box(a,b,c,e,t=1):d.rectangle((a,b,c,e),fill=t)
 def line(*p,c=1,w=1):d.line(p,c,w)
 def poly(*p,c=1):d.polygon(p,c,1)
 walk=6<=k<=9
 sit=10<=k<=15
 back=k==5
 y=16+(k in [1,7,9,15,17])+(2 if sit else 0)
 if k in (16,17):
  line((46,47),(46,6),w=2)
  poly((13,14),(15,10),(19,7),(28,4),(39,2),(40,0),(41,2),(50,3),(58,7),(63,13),(56,11),(49,14),(41,11),(30,14),(22,11))
  line((18,10),(23,7),(35,4),c=0)
  line((31,12),(35,6),(39,4),c=0)
  line((50,12),(46,6),(43,4),c=0)
 if sit:
  box(15,48,49,50);box(17,51,19,57);box(45,51,47,57)
  for x in (25,34):
   line((x,48),(x+2,54),(x+6,54),w=3)
 else:
  step=[-4,0,4,0][k-6] if walk else 0
  for x,t in [(26,step),(35,-step)]:
   line((x,49),(x+t,55),w=4);box(x+t-1,55,x+t+3,57)
 # coat and lapels
 poly((24,42),(37,42),(42,45),(44,52),(37,51),(30,53),(19,51),(21,45))
 line((24,44),(23,48),(29,51),c=0)
 line((37,44),(39,48),(32,51),c=0)
 if not back:
  poly((26,43),(35,43),(31,49),c=0);box(30,45,31,47)
 else:line((26,46),(31,48),(36,46),c=0)
 # head and asymmetric hair
 x=13+(-2 if k==2 else 2 if k==3 else 0)
 if back:
  poly((x+5,y+16),(x+29,y+16),(x+26,y+25),(x+20,y+29),(x+10,y+27),c=0)
  for j in (9,14,20,25):line((x+j,y+19),(x+j-2,y+25))
 else:
  poly((x+6,y+17),(x+28,y+18),(x+23,y+25),(x+17,y+28),(x+9,y+25),c=0)
  for j,row in enumerate(hat[18:28]):
   for i,v in enumerate(row):
    if v=='#':d.point((x+i,y+18+j),1)
  box(x+12,y+20,x+14,y+22,0)
  if k in (1,11,14,15,18):line((x+12,y+22),(x+15,y+22))
  else:
   ex=x+12+(k==3)
   box(ex,y+20,ex+2,y+22);d.point((ex,y+20),0)
 hy=y+(-2 if k in (4,19) else 2 if k in (14,15,18) else 0)
 for j,row in enumerate(hat[:20]):
  for i,v in enumerate(row):
   if v=='#':d.point((x+i,hy+j),1)
 if k in (4,18,19):
  line((22,47),(15,43),(17,36 if k==18 else 33),w=4)
  box(16,32 if k!=18 else 35,19,35 if k!=18 else 38,0)
  line((9,33),(6,31));line((10,29),(9,26))
 if walk:
  d.rectangle((45,44,51,49),outline=1,width=2);box(40,47,56,57)
  box(42,49,54,55,0);box(44,48,45,56);box(51,48,52,56)
  line((39,44),(43,46),(47,44),w=3)
 if k in (10,11):
  a=44 if k==10 else 40
  line((38,47),(42,a+2),w=3)
  box(26,a-1,42,a+6,0)
  d.rectangle((37,a,41,a+3),outline=1)
  poly((27,a),(37,a),(35,a+5),(29,a+5),c=0)
  line((26,a+6),(39,a+6),w=2)
  line((28,a+1),(36,a+1))
  for u in (29,34):
   line((u,a-2),(u+1,a-4),(u,a-6))
 if k in (12,13):
  poly((18,41),(30,44),(43,41),(42,51),(30,54),(19,51),c=0)
  line((30,44),(30,54));line((20,44),(28,46));line((33,46),(41,44))
  line((20,47),(26,48));line((33,49),(40,47))
  if k==13:poly((30,45),(35,39),(35,48),(30,53),c=0)
 if k in (14,15):
  for j in range(2+k-14):
   a,b=41+j*5,19-j*6
   line((a,b),(a+4,b),(a,b+4),(a+4,b+4))
 if k in (16,17):line((39,45),(46,43),w=3)
 if k==19:line((51,26),(51,32),w=2);box(51,35,52,36)
 return im
frames=[pose(k) for k in range(20)]
raw=b''.join(im.tobytes() for im in frames)
(root/'src/pocket.h').write_text('static const uint8_t sprites[] = {\n'+'\n'.join(','.join(map(str,raw[i:i+32]))+',' for i in range(0,len(raw),32))+'\n};\n')
def green(im):return Image.composite(Image.new('RGB',im.size,(13,36,22)),Image.new('RGB',im.size,(167,226,88)),im)
sheet=Image.new('1',(320,128))
for i,k in enumerate([0,4,5,6,8,10,11,12,15,16]):sheet.paste(frames[k],(64*(i%5),64*(i//5)))
green(sheet.resize((960,384),0)).save(root/'poses.png')
