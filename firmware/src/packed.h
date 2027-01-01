#pragma once
#include <packed_data.h>

namespace Packed {
inline bool ink(int frame,int pixel){
 const auto row=pocketIndex[frame*64+pixel/64];
 return pocketPool[row*8+(pixel%64)/8]&(128>>(pixel&7));
}
// Every row is independently addressable, including printer bands rendered out of order.
template<int Width>
inline void unpack(const uint8_t *src, uint8_t *out){
 const uint8_t *end=out+Width;
 while(out<end){
  const unsigned tag=*src++;
  if(tag&128){
   const unsigned n=tag&127;
   memset(out,*src++,n);
   out+=n;
  }else{
   memcpy(out,src,tag);
   out+=tag;
   src+=tag;
  }
 }
}
template<class T>
void page(const uint8_t *pool,const T *index,int frame,uint8_t *out){
 uint8_t bits[40];
 for(int y=0;y<240;y++){
  unpack<40>(pool+index[frame*240+y],bits);
  for(uint8_t b:bits){
   for(int shift=6;shift>=0;shift-=2){
    unsigned pair=b>>shift;
    *out++=((pair>>1)&1)|((pair&1)<<4);
   }
  }
 }
}
}
