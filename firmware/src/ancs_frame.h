// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "app_names.h"
// One ANCS Get Notification Attributes transaction, potentially split at any byte.
struct AncsFrame {
 unsigned char data[512];
 unsigned size,uid;
 bool detail;
 unsigned char app;
 char title[49];
 void reset(unsigned id,bool full){size=0;uid=id;detail=full;app=0;title[0]=0;}
 static unsigned get(const unsigned char* p){
  return unsigned(p[0])|unsigned(p[1])<<8|unsigned(p[2])<<16|unsigned(p[3])<<24;
 }
 static void append(char* out,unsigned& used,const unsigned char* p,unsigned n){
  for(unsigned i=0;i<n;){
   unsigned a=p[i],len=a<128?1:a>=194&&a<224?2:a>=224&&a<240?3:a>=240&&a<245?4:0;
   if(!len||i+len>n||used+len>96)break;
   for(unsigned j=1;j<len;j++)if((p[i+j]&192)!=128){out[used]=0;return;}
   if((a==224&&p[i+1]<160)||(a==237&&p[i+1]>=160))break;
   if(len==4){i+=4;continue;}
   if(a<=32||a==127){if(used&&out[used-1]!=' ')out[used++]=' ';i++;continue;}
   while(len--)out[used++]=char(p[i++]);
  }
  out[used]=0;
 }
 int feed(const unsigned char* p,unsigned n,char* out){
  if(n>sizeof(data)-size)return -1;
  for(unsigned i=0;i<n;i++)data[size++]=p[i];
  if(size<5)return 0;
  if(data[0]!=0||get(data+1)!=uid)return -1;
  unsigned off=5,used=0;out[0]=0;
  for(unsigned i=0;i<(detail?3u:1u);i++){
   if(off+3>size)return 0;
   if(data[off]!=(i==2?3:i))return -1;
   unsigned len=data[off+1]+256u*data[off+2];off+=3;
   if(len>(i==0?255u:i==1?48u:96u))return -1;
   if(off+len>size)return 0;
   const unsigned char *v=data+off;
   if(!i)app=AppNames::find(v,len,true);
   if(app){
    // Keep ANCS title and message separate, even when either contains " / ".
    if(i==1){unsigned chars=0;append(title,chars,v,len);}
    if(i==2)append(out,used,v,len);
   }else if(!i){
    unsigned start=0;
    for(unsigned j=0;j+1<len;j++)if(v[j]=='.')start=j+1;
    append(out,used,v+start,len-start<24?len-start:24);
    if(!used)append(out,used,(const unsigned char*)"iPhone",6);
   }else if(len){
    append(out,used,(const unsigned char*)(i==1?" / ":" "),i==1?3:1);
    append(out,used,v,len);
   }
   off+=len;
  }
  if(!detail&&!app)append(out,used,(const unsigned char*)" / New notification",19);
  return off==size?1:-1;
 }
};
