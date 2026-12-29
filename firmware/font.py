from PIL import Image,ImageFont,ImageDraw
from pathlib import Path
import struct
root=Path(__file__).parent
font=ImageFont.truetype("C:/Windows/Fonts/NotoSansSC-VF.ttf",16)
font.set_variation_by_axes([450])
gb=[bytes([a,b]).decode('gb2312','replace')[0] for a in range(161,248) for b in range(161,255)]
chars=sorted(set(gb+list(''.join(chr(i) for i in range(32,127))+'…—“”‘’·□〇　～')))
def glyph(c):
 im=Image.new('L',(16,16));d=ImageDraw.Draw(im)
 d.text((0,-2),c,font=font,fill=255)
 if ord(c)<128 and font.getlength(c)>8:
  narrow=im.crop((0,0,round(font.getlength(c)),16)).resize((8,16))
  im=Image.new('L',(16,16));im.paste(narrow,(0,0))
 return im.point(lambda x:255 if x>=100 else 0,'1').tobytes()
data=struct.pack('<%dH'%len(gb),*map(ord,gb))+struct.pack('<%dH'%len(chars),*map(ord,chars))+b''.join(map(glyph,chars))
assert len(chars)==7544 and len(data)==272852
(root/'reader.bin').write_bytes(data)
print(len(chars),len(data))

