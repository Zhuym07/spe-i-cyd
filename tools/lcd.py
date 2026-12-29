import numpy as np,math
from PIL import Image,ImageDraw,ImageFont
rng=np.random.default_rng(1999)
x,y=np.meshgrid(np.arange(320),np.arange(240))
rain=rng.random((90,4))
skyline=[]
for i in range(-10,320,11):
 h=int(rng.integers(5,37))
 skyline.append((i,h,rng.random((8,3))))
def screen(t):
 ink=(13,36,22)
 power=min(1,max(0,(t-.27)*4))
 back=np.clip(1.-.21*((x-155)**2/26000+(y-81)**2/26000)+.08*np.exp(-((y-(t*117)%300)/23)**2),0,1)
 back*=.982+.018*(y%2)
 a=(back[:,:,None]*np.array([167,226,88])[None,None,:]*(.07+.93*power)).astype('uint8')
 im=Image.fromarray(a);d=ImageDraw.Draw(im)
 if t<12.:
  # low-resolution segmented alarm
  for i in range(-17,18):
   for j in range(-17,18):
    if 15.3<math.hypot(i,j)<16.7 or (abs(i)<=1 and (-10<=j<=3 or 7<=j<=9)):
     u,v=157+i*5,117+j*5
     d.rectangle((u,v,u+4,v+4),ink)
  f=((t-2.5)/1.25)%1
  for j in range(2):
   rad=86+int(37*f)+j*7
   if rad<119:
    for ang in [-37,143]:d.arc((160-rad,120-rad,160+rad,120+rad),ang,ang+74,fill=(60,102,41),width=2)
  for i in range(5):d.rectangle((14+i*5,23-i*3,16+i*5,25),ink)
  d.rectangle((276,13,302,24),outline=ink,width=2);d.rectangle((303,16,305,21),ink)
  for i in range(3):d.rectangle((279+7*i,16,283+7*i,21),ink)
  if .26<=t<1.76 and (t-.26)%.5<.12:im=Image.fromarray((np.array([181,249,101])-np.asarray(im)).clip(0,255).astype('uint8'))
 else:
  for i,h,b in skyline:
   d.rectangle((i,233-h,i+11,240),(42,74,31))
   if i%3==0:d.line((i+4,233-h,i+4,225-h),ink,1)
   for j in range(h//4):
    for k in range(3):
     if b[j,k]>.63:d.rectangle((i+k*3+1,235-h+j*4,i+k*3+2,236-h+j*4),(110,157,58))
  d.rectangle((0,232,319,239),ink)
  for u,v,w,q in rain:
   X=int((u*320+t*11)%320);Y=int((v*265-t*(34+66*w))%265)
   if 60<Y<158 and 18<X<302:continue
   d.line((X,Y,X-1,Y+int(3+q*10)),(94,146,49) if q<.75 else (53,94,40),1)
  # message glyphs on a half-resolution grid
  msg=Image.new('L',(160,120));m=ImageDraw.Draw(msg)
  font=ImageFont.truetype('C:/Windows/Fonts/consolab.ttf',22)
  lines=['The Storm','is coming']
  count=sum(t>=12.48+i*.13+.32*(i>=9) for i in range(18))
  for j,l in enumerate(lines):
   n=max(0,min(9,count-j*9))
   m.text((24,33+23*j),l[:n],255,font)
   if (j==0 and count<9 or j==1 and count>=9) and (count<18 or t%.94<.49):
    b=24+int(font.getlength(l[:n]))
    m.rectangle((b,53+23*j,b+9,55+23*j),255)
  im.paste(ink,(0,0,320,240),msg.point(lambda v:255 if v>100 else 0).resize((320,240),0))
  if t<12.34:im.paste((146,204,72),(0,int(240*(t-12)/.34),320,240))
 return im.convert('RGBA').transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes()
