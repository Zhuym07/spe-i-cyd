"""Abbreviated preview of the firmware sprite cycle."""
from pocket import *
sequence=[]
for i in range(144):
 im=Image.new('1',(320,240));d=ImageDraw.Draw(im)
 x=160
 k=[0,1,2,3,19,4,18,5][i//6] if i<48 else 0
 if 48<=i<80:
  k=6+i%4;x=160+(i-48)*14
  if x>=380:x-=448
 elif i>=80:k=[10,11,10,12,13,12,16,17,16,17,14,15,14,15,1,0][(i-80)//4]
 d.rectangle((12,8,35,19),outline=1,width=2);d.line((12,24,307,24),1,2)
 for j in range(3):d.rectangle((16+j*6,11,19+j*6,16),1)
 for j in range(5):d.rectangle((277+j*6,16-3*j,280+j*6,19),1)
 for j in range(45):
  a=10+j*7;h=3+(j*17+j*j*3)%25
  if abs(a-x)>86:d.rectangle((a,204-h,a+6,204),1)
 d.line((10,204,309,204),1,2)
 d.line([(149,222),(160,212),(170,222)],1,2)
 d.line((139,227,180,227),1,2)
 f=frames[k].resize((192,192),0)
 im.paste(1,(x-96,30,x+96,222),f)
 if k in (16,17,6,7,8,9):
  for j in range(39):
   a=(j*137+i)%312;b=33+(j*73+170-i*100//(10+j%7))%170
   if abs(a-x)>93:d.line((a,b,a,b+5+j%6),1,2)
 sequence.append(green(im))
sequence[0].save(root/'Idle.gif',save_all=True,append_images=sequence[1:],duration=110,loop=0)
