"""SPE-I / Signal in rain. Original 20.5-second electronic cue, 48 kHz stereo.
Run with Python 3, NumPy and SciPy. Output is created next to this script.
"""
import numpy as np, wave
from pathlib import Path
from scipy.signal import butter,sosfilt
sr=48000
out=np.zeros((int(sr*20.5),2))
rng=np.random.default_rng(99)
tau=2*np.pi
def put(start,a,p=0):
 i=round(start*sr);n=min(len(a),len(out)-i)
 if n>0:out[i:i+n]+=a[:n,None]*np.array([(1-p)**.5,(1+p)**.5])
def sec(s):return np.arange(round(s*sr))/sr
def env(t,a=.01,r=.03):return np.minimum(1,t/a)*np.minimum(1,(t[-1]-t)/r)
def tone(f,t,ph=0):return np.sin(tau*f*t+ph)
def hz(m):return 440*2**((m-69)/12)
def noise(t,lo,hi):return sosfilt(butter(2,[lo,hi],fs=sr,btype='bandpass',output='sos'),rng.normal(0,1,len(t)))
# Quartz transducer and a very short return
for n in range(3):
 t=sec(.143);a=env(t,.003,.022)*(.127*tone(1344,t)+.035*tone(2688,t)+.009*tone(4032,t))
 at=.4+.7*n
 put(at,a);put(at+.109,a*.14,-.43);put(at+.227,a*.061,.5)
# Air, soft reversal into the lens cuts and separation
for p in [-.72,.72]:
 t=sec(20.5);put(0,.02*noise(t,230,2350)*env(t,.8,1.3),p)
 for end in [2.5,5,7.65,9.15,11.8,17.5]:
  t=sec(.86);put(end-.76,.075*noise(t,400,3700)*env(t,.75,.115)*np.exp(-6*np.abs(t-.76)),p)
# Detuned sustained voicings
for start,chord in zip([1.92,4.42,6.92,9.42,11.92,14.42,16.92],[[45,52,59,60,64],[41,48,55,60,64],[38,45,52,60,65],[40,47,54,59,62],[41,48,55,60,64],[43,50,57,59,62],[45,52,59,60,64]]):
 t=sec(4.1)
 for n,m in enumerate(chord):
  for p in [-.65,.65]:
   f=hz(m)*2**(p*7/1200)
   a=tone(f,t,rng.uniform(0,tau))+.19*tone(f*2,t)+.078*tone(f*3,t)
   put(start+n*.032,a*.024*(1+.17*tone(.47,t))*env(t,.57,1.56),p)
# Muted bass heartbeat and soft filtered hats
for i,m in enumerate([33,33,40,33,29,29,36,29,26,26,33,38,28,28,35,40,29,29,36,29,31,31,38,43,33,33,40,33]):
 start=2.5+i*.625
 t=sec(.7);a=.098*tone(hz(m),t)+.032*tone(2*hz(m),t)
 put(start,a*np.exp(-3*t)*env(t,.035,.18)*(.53 if i%2 else 1))
 if i in [0,3,4,7,8,12,14,20,23,24]:
  t=sec(.48);put(start,.245*np.sin(tau*(50*t+2.3*(1-np.exp(-48*t))))*np.exp(-10*t)*env(t,.003,.035))
 for j in [.3125,.46875]:
  t=sec(.11);put(start+j,noise(t,5800,10700)*env(t,.003,.01)*np.exp(-48*t)*(.029 if j==.3125 else .011),rng.uniform(-.7,.7))
# Glass FM motif with stereo delay
for beat,m,amp in [(0,76,1),(1.5,71,.69),(2,72,.71),(4,79,.85),(5.5,76,.6),(7,69,.55),(8,74,.94),(10,72,.55),(11.5,69,.62),(12,71,.95),(13.5,78,.62),(14,76,.48),(20,79,.58),(22,74,.5),(23.5,71,.4),(24,76,1),(26,72,.53),(27,71,.33)]:
 start=2.5+beat*.625
 t=sec(2.1);f=hz(m)
 a=np.sin(tau*f*t+1.28*tone(f*2.008,t)*np.exp(-11*t))+.18*tone(f*1.005,t)
 a*=amp*.088*env(t,.006,.3)*np.exp(-3.8*t)
 for k,v in enumerate([1,.26,.14,.081,.04]):put(start+.46875*k,a*v,(-1)**k*.46)
# Latch transients
for start in [4.94,5.12,5.36,7.58,9.04,11.31,11.56,11.73]:
 t=sec(.13)
 a=(.17*noise(t,800,5400)+.068*tone(370,t)+.035*tone(2130,t))*env(t,.001,.03)*np.exp(-55*t)
 put(start,a,-.36);put(start+.035,a*.55,.46)
for i in range(18):
 t=sec(.054);put(12.48+i*.13+.32*(i>=9),(.064*noise(t,1260,7000)+.031*tone(890+73*(i%3),t))*env(t,.001,.01)*np.exp(-100*t),.16*(-1)**i)
out*=np.clip((20.5-sec(20.5))/1.12,0,1)[:,None]
out=np.tanh(1.58*out);out*=.82/np.max(abs(out))
with wave.open(str(Path(__file__).with_suffix('.wav')),'wb') as w:
 w.setparams((2,2,sr,0,'NONE',''));w.writeframes((out*32767).astype('<i2').tobytes())
