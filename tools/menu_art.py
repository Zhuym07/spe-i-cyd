from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import io, re, zipfile, sys
p=Path(__file__).resolve().parents[1]/'firmware/src'
def read(name):
 return bytes(map(int,re.findall(r'\d+',(p/(name+'.h')).read_text().split('{',1)[1])))
def pack(name,raw):
 return 'static const uint8_t '+name+'[] = {\n'+'\n'.join(','.join(map(str,raw[i:i+32]))+',' for i in range(0,len(raw),32))+'\n};\n'
def icons():
 pages=read('pages')
 tiles=read('tiles')
 def crop(buf,index,x,y,w=28,h=28):
  im=Image.frombytes('1',(320,240),buf[index*9600:][:9600])
  return im.crop((x,y,x+w,y+h))
 def row(n,r):return crop(pages,n,21,40+r*33)
 def tile(i):return crop(tiles,1,20+151*(i%2),51+55*(i//2),30,30)
 result=[row(0,0),row(0,1),tile(5),row(4,1),row(0,3),row(0,4),row(1,0),row(1,1),row(1,3)]
 def symbol(lines,boxes=[]):
  im=Image.new('1',(28,28));d=ImageDraw.Draw(im)
  for l in lines:d.line(l,1,2)
  for box in boxes:d.rectangle(box,outline=1,width=2)
  return im
 power=symbol([[(14,1),(14,14)]])
 ImageDraw.Draw(power).arc((3,3,25,25),-65,245,1,2)
 audio=symbol([[(2,10),(7,10),(13,4),(13,23),(7,17),(2,17),(2,10)],[(17,9),(20,12),(20,16),(17,19)],[(21,5),(25,10),(25,18),(21,23)]])
 language=symbol([[(14,5),(14,16)],[(3,10),(24,10)],[(10,21),(5,25),(5,21)]],[(1,2,26,21),(6,7,21,13)])
 update=symbol([[(14,1),(14,18)],[(7,11),(14,18),(21,11)],[(3,17),(3,24),(25,24),(25,17)]])
 info=symbol([[(14,7),(14,9)],[(11,12),(14,12),(14,20)],[(10,20),(18,20)]])
 ImageDraw.Draw(info).ellipse((2,2,26,26),outline=1,width=2)
 bt=symbol([[(5,6),(20,19),(13,25),(13,2),(20,8),(5,21)]])
 result.extend([power,row(4,4),audio,row(4,1),language,row(4,2),update,row(4,3),info,row(4,0),bt])
 result.extend(tile(i) for i in [0,2,1,3,4,5])
 monitor=symbol([[(14,21),(14,25)],[(7,25),(21,25)]],[(1,2,26,20)])
 street=symbol([],[(1,10,8,24),(8,3,17,24),(17,14,25,24),(11,7,13,9),(11,14,13,16)])
 result.extend([monitor,street,row(0,1),tile(1)])
 radio=symbol([[(14,12),(14,26)],[(9,7),(6,12),(9,17)],[(19,7),(22,12),(19,17)],[(5,3),(1,12),(5,21)],[(23,3),(27,12),(23,21)]],[(12,10,16,14)])
 phone=symbol([[(11,5),(16,5)],[(12,22),(15,22)]],[(6,1,21,26)])
 result.extend([radio,phone])
 for icon in result:
  icon=icon.crop(icon.getbbox())
  im=Image.new('1',(32,32));im.paste(icon,((32-icon.width)//2,(32-icon.height)//2))
  yield im
def make():
 # Official 12px monospaced TTF zip, v2026.11.10. Only bake the UI glyphs.
 z=zipfile.ZipFile(sys.argv[1])
 font=ImageFont.truetype(io.BytesIO(z.read('fusion-pixel-12px-monospaced-zh_hans.ttf')),12)
 nav=(p/'navigation.h').read_text(encoding='utf8')
 chars=set(''.join(re.findall(r'"([^"\n]*)"',nav))+'基金会联络器返回0123456789 /ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz')
 chars.update("跟随手机自动校时参与统计更换无线网络连接手动校时UTC+-:")
 chars=sorted(c for c in chars if ord(c)>=32 and ord(c)<65536)
 data=bytearray()
 for c in chars:
  im=Image.new('1',(16,12))
  ImageDraw.Draw(im).text((0,0),c,font=font,fill=1)
  assert im.getbbox() or c==' ',c
  data.extend(im.tobytes())
 result='// Menu pixels. Fusion Pixel 12 (SIL OFL 1.1), see NOTICE.md.\n#pragma once\n'
 result+='static const uint16_t menuCodes[]={'+','.join(str(ord(c)) for c in chars)+'};\n'
 result+=pack('menuFont',data)+pack('menuIcons',b''.join(i.tobytes() for i in icons()))
 (p/'menu_art.h').write_text(result,encoding='utf8')
if __name__=='__main__':make()
