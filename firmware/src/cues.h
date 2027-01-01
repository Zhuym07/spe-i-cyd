#pragma once
// 16 kHz timeline. Pure sample lookup lets DAC and A2DP pause/restart independently.
// Original cue parameters in tools/score_extended.py. No floats or allocation in callbacks.
namespace Cues {
inline int sine(unsigned phase){
 static const uint8_t quarter[]={0,3,6,9,12,16,19,22,25,28,31,34,37,40,43,46,49,51,54,57,60,63,65,68,71,73,76,78,81,83,85,88,90,92,94,96,98,100,102,104,106,107,109,111,112,113,115,116,117,118,120,121,122,122,123,124,125,125,126,126,126,127,127,127,127};
 unsigned step=phase&63;
 int a=quarter[(phase&64)?64-step:step];
 return (phase&128)?-a:a;
}
inline int pulse(unsigned t){
 if(t>=2288)return 0;
 // 1344 Hz = 21 cycles per 250 samples, plus two harmonics.
 unsigned phase=(t*21*256+125)/250;
 int wave=127*sine(phase)+35*sine(2*phase)+9*sine(3*phase);
 int env=t<48?t*256/48:t>=1936?(2288-t)*256/352:256;
 return wave*env/256;
}
inline int click(unsigned t,unsigned key){
 if(t>=864)return 0;
 static const uint8_t fall[]={255,231,209,189,171,155,140,127,115,104,94,85,77,69,63,57,51,47,42,38,35,31,28,26,23,21,19,17,16,14,13,11,10,9,9,8,7,6,6,5,5,4,4,3,3,3,3,2,2,2,2,2,1,1,1};
 unsigned phase=(t*(890+73*(key%3))*256+8000)/16000;
 auto noise=[](uint32_t x){
  x*=0x9e3779b1u;x^=x>>16;x*=0x85ebca6bu;
  return int(x>>24)-128;
 };
 unsigned seed=key*1000+t;
 int wave=31*sine(phase)+38*(noise(seed)-noise(seed+1));
 int env=fall[t/16]+(fall[t/16+1]-fall[t/16])*int(t%16)/16;
 if(t<16)env=env*int(t)/16;
 if(t>=704)env=env*int(864-t)/160;
 return wave*env/255;
}
inline int sample(unsigned i){
 int v=0;
 if(i>=6400 && i<6400+3*11200){
  unsigned t=(i-6400)%11200;
  if(t>=5920)return 0;
  v=pulse(t)+pulse(t-1744)*137/1000+pulse(t-3632)*59/1000;
 }else if(i>=199680){
  unsigned t=i-199680;
  if(t>=9*2080+5120)t-=5120;
  else if(t>=9*2080)return 0;
  if(t>=18*2080)return 0;
  v=click(t%2080,t/2080);
 }
 // Original signed 8-bit level (115 / 127000), rounded symmetrically.
 return (v*115+(v<0?-63500:63500))/127000;
}
}
