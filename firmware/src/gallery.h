// SPF-I — Zhuym07 / CkarFly. GPL-3.0-only, see TERMS.md.
// SPF-I V19. Eight logical slots and a spare page for atomic replacement.
namespace Gallery {
struct Header {uint32_t magic,gen,height,sum;};
constexpr uint32_t magic=0x324B5350;
struct Slot{uint32_t gen;int copy;};
Slot slots[8]={};
using Thumb=uint8_t[64][6];
Thumb *thumbs=nullptr;
bool saving=false;
int selected=-1;
String info;
constexpr int pages=9;
constexpr size_t stride=0x6000;
static_assert(640*38+sizeof(Header)<=stride,"sketch capacity");
static_assert(pages*stride<=0x38000,"sketch partition");
const esp_partition_t *part=nullptr;
bool mount(bool){
 part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,(esp_partition_subtype_t)0x40,"sketch");
 return part&&part->address==0x3b8000&&part->size==0x38000;
}
uint32_t update(uint32_t h,const uint8_t *row){
 for(int i=0;i<38;i++)h=(h^row[i])*16777619u;
 return h;
}
uint32_t digest(uint32_t g){
 uint32_t h=g^extent^magic;
 for(int y=0;y<extent;y++)h=update(h,rowAt(y));
 return h;
}
uint32_t read(int slot,int copy,bool load=false,Thumb *thumb=nullptr){
 if(!part||copy<0||copy>=pages)return 0;
 size_t base=copy*stride;
 Header a;
 if(esp_partition_read(part,base,&a,sizeof a)!=ESP_OK||a.magic!=magic+slot||!a.gen||!a.height||a.height>640)return 0;
 uint32_t h=a.gen^a.height^magic;
 int step=max(7,int(a.height+63)/64);
 PenRow buf;
 for(int y=0;y<int(a.height);y++){
  if(esp_partition_read(part,base+sizeof a+y*38,buf,38)!=ESP_OK)return 0;
  h=update(h,buf);
  if(load)memcpy(rowAt(y),buf,38);
  if(thumb)for(int x=0;x<304;x++)if(buf[x/8]&(128>>(x%8))){
   int u=(48-304/step)/2+x/step;
   (*thumb)[y/step][u/8]|=128>>(u%8);
  }
 }
 if(a.sum!=h)return 0;
 if(load){extent=a.height;trimInk();}
 return a.gen;
}
bool save(int slot,Slot old){
 if(!hasInk||!extent||!mount(true))return false;
 // Never erase a current generation. Write payload before committing the header.
 bool used[pages]={};
 for(auto &v:slots)if(v.gen)used[v.copy]=true;
 int page=0;while(page<pages&&used[page])page++;
 if(page==pages||old.gen==UINT32_MAX||extent>640)return false;
 const size_t base=page*stride;
 Header h{magic+uint32_t(slot),old.gen+1,uint32_t(extent),digest(old.gen+1)};
 if(esp_partition_erase_range(part,base,stride)!=ESP_OK)return false;
 for(int y=0;y<extent;y+=160){
  size_t n=min(160,extent-y)*38;
  if(esp_partition_write(part,base+sizeof h+y*38,rowAt(y),n)!=ESP_OK)return false;
 }
 if(esp_partition_write(part,base,&h,sizeof h)!=ESP_OK||read(slot,page)!=h.gen)return false;
 slots[slot]={h.gen,page};return true;
}
void closeGrid(){free(thumbs);thumbs=nullptr;}
void grid(bool write){
 saving=write;info="";closeGrid();selected=-1;
 thumbs=(Thumb*)calloc(8,sizeof(Thumb));
 if(!thumbs){mode=Result;status(uiText("内存不足","Low memory"));return;}
 bool available=mount(write);
 if(!available&&write){closeGrid();mode=Result;status(uiText("机内存储不可用","Storage unavailable"));return;}
 for(int i=0;i<8;i++){
  slots[i]={0,-1};
  if(available)for(int page=0;page<pages;page++){
   uint32_t g=read(i,page);
   if(g>slots[i].gen)slots[i]={g,page};
  }
  if(slots[i].gen)read(i,slots[i].copy,false,&thumbs[i]);
 }
 mode=GalleryGrid;nextDraw=0;
}
void draw(){
 using Shelf::text;
 memset(pixels,0,sizeof pixels);Shelf::title(saving?uiText("选择保存位置","Save to slot"):uiText("画廊","Gallery"),"GALLERY");
 int count=0;
 for(int k=0;k<8;k++){
  int x=7+77*(k%4),y=36+84*(k/4);
  rect(x,y,73,81);rect(x+1,y+1,71,79,0);
  text(x+3,y+2,String(k+1));
  if(slots[k].gen){
   count++;
   for(int j=0;j<64;j++)for(int i=0;i<48;i++)if(thumbs[k][j][i/8]&(128>>(i%8)))rect(x+14+i,y+12+j,1,1);
  }else{rect(x+30,y+41,13,1,4);rect(x+36,y+35,1,13,4);}
 }
 text(12,215,info.length()?info:String(count)+" / 8   "+(saving?uiText("选择画位","Choose slot"):uiText("点选作品","Open drawing")),217);
}
void storeAt(int i){
 bool ok=save(i,slots[i]);closeGrid();mode=Proof;
 info=ok?String(uiText("已保存  #","Saved #"))+String(i+1):uiText("保存失败","Save failed");nextDraw=0;
}
void pick(int x,int y){
 if(y<36||y>=204||x<7||x>=315)return;
 int i=(y-36)/84*4+(x-7)/77;
 selected=i;
 if(saving){
  if(slots[i].gen)mode=ReplaceArt;else storeAt(i);
 }else if(slots[i].gen){
  closeGrid();kind=4;
  if(!newPad()||!read(i,slots[i].copy,true)){leavePad();mode=Result;status(uiText("读取失败","Read failed"));return;}
  info=String(uiText("作品  #","Drawing #"))+String(i+1);mode=Proof;
 }else info=uiText("空画位","Empty slot");
 nextDraw=0;
}
void put32(uint8_t *dest,uint32_t v){memcpy(dest,&v,4);}
bool writeBMP(File &f){
 uint8_t header[62]={66,77};
 put32(header+2,62+extent*40);put32(header+10,62);put32(header+14,40);
 put32(header+18,304);put32(header+22,extent);header[26]=1;header[28]=1;
 put32(header+34,extent*40);header[46]=2;header[54]=header[55]=header[56]=255;
 if(f.write(header,62)!=62)return false;
 uint8_t row[40]={};
 for(int y=extent-1;y>=0;y--){
  memcpy(row,rowAt(y),38);
  if(f.write(row,40)!=40)return false;
 }
 return true;
}
void exportCard(){
 info=uiText("未检测到 TF 卡","No card");
 if(!hasInk||Shelf::mounted||!SD.begin(5,SPI,8000000,"/sd",4,false))return;
 info=uiText("TF 写入失败","Card write failed");
 if(SD.exists("/SKETCH")||SD.mkdir("/SKETCH")){
  char name[30];
  for(int i=1;i<10000;i++){
   snprintf(name,sizeof name,"/SKETCH/S%04d.BMP",i);
   if(SD.exists(name))continue;
   File f=SD.open(name,FILE_WRITE);
   if(f){
    bool ok=writeBMP(f);f.close();
    File verify=SD.open(name,FILE_READ);
    if(ok&&verify&&verify.size()==62+extent*40)info=name;
    verify.close();
   }
   break;
  }
 }
 SD.end();nextDraw=0;
}
}
