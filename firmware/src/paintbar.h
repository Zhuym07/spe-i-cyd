// SPF-I — Zhuym07 / CkarFly. GPL-3.0-only, see TERMS.md.
// Absolute pattern origin keeps the halftone in register across all viewports.
uint8_t tone=0;
int brushR=1,rubberR=8,editR=1;
bool selectTool(bool rubber){
 if(eraser!=rubber){eraser=rubber;return false;}
 editR=eraser?rubberR:brushR;
 return true;
}
int scaledRadius(int base,int level){
 if(!variablePen)return base;
 if(level==0)return base/2;
 if(level==1)return base;
 if(level==2)return base+max(1,(base+2)/4);
 return base+max(2,(base+1)/2);
}
int capR(){return eraser?20:10;}
int minR(){return eraser?1:0;}
void slide(int x){
 int span=capR()-minR();
 int v=minR()+(constrain(x-44,0,232)*span+116)/232;
 if(v!=editR){editR=v;nextDraw=0;}
}
void sizePanel(){
 using Shelf::text;using Shelf::btn;
 rect(0,0,320,240,5);
 rect(20,20,289,211);rect(14,14,290,211);rect(15,15,288,209,0);
 rect(18,18,282,29);text(30,24,eraser?"橡皮大小":"画笔大小",164,0);
 text(197,24,String(2*editR+1)+" px",293,0);
 int thin=eraser?editR:scaledRadius(editR,0),thick=eraser?editR:scaledRadius(editR,3);
 for(int i=0;i<=192;i++){
  int q=i<96?thin+((editR-thin)*i+48)/96:editR+((thick-editR)*(i-96)+48)/96;
  int y=76+(eraser?0:int(5*sinf(i*.032725f)));
  for(int j=-q;j<=q;j++){
   int dx=int(sqrtf(q*q+q-j*j));
   rect(64+i-dx,y+j,2*dx+1,1);
  }
 }
 int thumb=44+(editR-minR())*232/(capR()-minR());
 rect(43,121,235,5);rect(44,122,233,3,0);
 for(int k=0;k<=capR()-minR();k++)rect(44+232*k/(capR()-minR()),137,1,4);
 rect(thumb-7,110,15,26);rect(thumb-6,111,13,24,0);
 for(int i=-3;i<=3;i+=3)rect(thumb+i,115,1,16);
 text(32,146,"-");text(273,146,"+");
 if(!eraser&&variablePen)text(92,146,String("压感  ")+String(2*thin+1)+" - "+String(2*thick+1)+" px");
 btn(31,173,111,39,"取消");rect(167,173,118,39);text(210,185,"确定",280,0);
}
constexpr uint8_t patterns[4][4]={
 {15,15,15,15},{15,5,15,5},{10,5,10,5},{10,0,10,0}
};
bool halftone(int level,int x,int y){return patterns[level][y&3]&(8>>(x&3));}
static const uint16_t toolBits[][16]={
 {0x000c,0x001e,0x0033,0x0061,0x00d3,0x019e,0x031c,0x0638,0x0c70,0x18e0,0x31c0,0x6380,0x5700,0x6e00,0x7800,0xf000},
 {0x0000,0x03f8,0x060c,0x0c06,0x1803,0x3403,0x6206,0xc10c,0x8098,0xc070,0x60e0,0x31c0,0x1f80,0x0000,0x0fff,0x0000},
 {0x0000,0x0400,0x0c00,0x1c00,0x3ff0,0x7ffc,0xfffe,0x7c0e,0x3c07,0x1c03,0x0c03,0x0403,0x0006,0x003c,0x0038,0x0000}
};
void paintBar(){
 Shelf::text(5,3,chatPad?String("INK"):sketch?String(scrollY/120+1)+"/5":"签名");
 for(int k=0;k<3;k++){
  int x=41+34*k;
  bool hot=k==(eraser?1:0);
  rect(x,0,35,22);rect(x+1,1,33,20,hot?1:0);
  for(int y=0;y<16;y++)for(int i=0;i<16;i++)
   if(toolBits[k][y]&(0x8000>>i))rect(x+9+i,y+3,1,1,hot?0:1);
 }
 for(int k=0;k<4;k++){
  int x=147+k*31;
  rect(x,0,30,22);rect(x+1,1,28,20,0);
  if(k==tone){rect(x+2,2,26,18);rect(x+4,4,22,14,0);}
  for(int j=0;j<12;j++)for(int i=0;i<20;i++)
   if(halftone(k,i/2,j/2))rect(x+5+i,5+j,1,1);
 }
 rect(274,0,44,22);rect(275,1,42,20,variablePen?1:0);
 Shelf::text(280,3,"压感",317,variablePen?0:1);
}
