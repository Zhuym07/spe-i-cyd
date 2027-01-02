#pragma once
// SPF-I v1: 512-byte header, 17 little-endian page tables, 17 sectors per used page.
namespace CardFont {
struct Entry {uint32_t code;uint8_t bits[32];};
struct State {
 File font;
 uint16_t page[256],blocks;
 int plane=-1;
 Entry entries[64]={};
};
static State *state=nullptr;

static void stop(){
 delete state;state=nullptr;
}
static bool readAt(uint32_t offset,void *buf,size_t n){
 auto &font=state->font;
 return font.seek(offset)&&font.read((uint8_t*)buf,n)==n;
}
static void start(){
 stop();
 const char *path="/SPF-I/Fonts/Unicode.bin";
 if(!SD.exists(path))return;
 state=new(std::nothrow) State;
 if(!state)return;
 auto &font=state->font;
 font=SD.open(path,FILE_READ);
 uint32_t h[4];
 if(!font||!readAt(0,h,sizeof h)||memcmp(h,"SPFIFNT1",8)||!h[2]||h[2]>4352||
    h[3]!=font.size()||h[3]<9216u+8704u*h[2]){stop();return;}
 state->blocks=h[2];
}
static const uint8_t *lookup(uint32_t cp){
 if(!state||cp<128||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return nullptr;
 auto &plane=state->plane;auto &page=state->page;
 auto &e=state->entries[(cp^(cp>>6))&63];
 if(e.code==cp)return e.bits;
 int p=cp>>16;
 if(p!=plane){
  plane=-1;
  if(!readAt(512u*(p+1),page,sizeof page))return nullptr;
  plane=p;
 }
 uint16_t id=page[(cp>>8)&255];
 if(id>=state->blocks)return nullptr;
 // Each page has 256 consecutive 34-byte records, glyph plus a two-byte check.
 uint8_t rec[34];
 if(!readAt(9216u+8704u*id+(cp&255)*34,rec,sizeof rec))return nullptr;
 uint16_t check=0x811c;
 for(int i=0;i<32;i++)check=(check^rec[i])*257u;
 if(check!=(rec[32]|rec[33]<<8))return nullptr;
 memcpy(e.bits,rec,32);e.code=cp;return e.bits;
}
}
