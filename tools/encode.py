from pathlib import Path
import numpy as np,struct
from scipy.signal import resample_poly
root=Path('firmware')
s=Path('tools/lcd.py').read_text()
s=s[:s.index(' back=')]+' im=Image.new("RGB",(320,240));d=ImageDraw.Draw(im)\n'+s[s.index(' if t<12.'): ]
s=s[:s.index('  if .26')]+s[s.index('\n else:'):]
s=s[:s.index(' return im.convert')]+' return np.asarray(im)[:,:,0].flatten()'
exec(s)
palette=[0,13,60,42,110,94,53,146]
lut=np.zeros(256,dtype=np.uint32)
lut[palette]=np.arange(8)
prev=np.zeros(76800,dtype=np.uint32)
data=bytearray()
offsets=[]
for i in range(615):
 if i==480:prev.fill(0)
 a=lut[screen(i/30)]
 change=np.where(a!=prev,a,9)
 left=np.flatnonzero(np.r_[True,change[1:]!=change[:-1]])
 n=np.diff(np.r_[left,76800])
 sel=change[left]!=9
 offsets.append(len(data))
 for start,size in zip(left[sel],n[sel]):
  while size:
   l=min(size,4096)
   data.extend(struct.pack('<I',int(start)|(int(l-1)<<17)|(int(a[start])<<29)))
   start+=l;size-=l
 prev=a
offsets.append(len(data))
(root/'frames.bin').write_bytes(struct.pack('<616I',*offsets)+data)
print(len(data))
score=Path('tools/score_extended.py').read_text()
exec(score[:score.index('# Air')]+score[score.index('for i in range(18):'):score.index('out*=np.clip')])
samples=resample_poly(out.mean(axis=1),1,3)
pcm=np.clip(np.rint(samples*115),-32,32).astype('int8')
(root/'audio.bin').write_bytes(pcm.tobytes())
print(pcm.min(),pcm.max())

