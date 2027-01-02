// Synthetic independent bit-spread reference; no original material.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "xbox/native_index8.h"
static _Alignas(64) uint8_t raw[64+1024*1024+1024+64],indices[1024*1024],pal[256*3];
static unsigned trials,accepted,compared,slots;
static uint32_t place(unsigned x,unsigned y,unsigned w,unsigned h){
 unsigned i=0,b=0,v=0;while((1u<<i)<w||(1u<<i)<h){
  if((1u<<i)<w)v|=((x>>i)&1u)<<b++;if((1u<<i)<h)v|=((y>>i)&1u)<<b++;++i;
 }return v;
}
static bool within(const uint8_t *p,unsigned n,uint8_t v){for(unsigned i=0;i<n;++i)if(p[i]!=v)return false;return true;}
int main(void){uint8_t *dst=raw+64;
 for(unsigned w=16;w<=1024;w*=2)for(unsigned h=16;h<=1024;h*=2)for(unsigned entries=16;entries<=256;entries*=16){
   unsigned n=w*h,at=(n+63)/64*64,cap=at+1024;XboxIndex8Plan p={0};
   for(unsigned j=0;j<n;++j)indices[j]=(j*121u+(j/75)*21u+(j/w)*7u+17u)&255;
   for(unsigned j=0;j<256;j++){pal[j*3]=j*83u+3;pal[3*j+1]=j*47u+31;pal[3*j+2]=j*127u+15;}
   ++trials;bool should=((4*n+4095)/4096)>(cap+4095)/4096;
   assert(xbox_Index8Plan(w,h,n,entries,&p)==should);if(!should)continue;
   assert(p.index==n&&p.pal_at==at&&p.total==cap&&p.base_pages==(4*n+4095)/4096&&p.p8_pages==(cap+4095)/4096);
   ++accepted;assert(xbox_Index8Source(dst,cap,indices,n,pal,entries,w,h,&p));
   for(unsigned k=0;k<=1;++k){
    memset(raw,0xc5,64+cap+64);if(k){for(unsigned j=0;j<entries*3;j++)pal[j]^=139;}
    xbox_Index8Store(dst,&p,w,h,indices,pal,entries);
    assert(within(raw,64,0xc5)&&within(dst+cap,64,0xc5));
    for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){assert(dst[place(x,y,w,h)]==indices[w*y+x]);++compared;}
    for(unsigned j=0;j<256;j++){unsigned z=(j<entries?j:0)*3;uint32_t expected=0xff000000u|(pal[z]<<16)|(pal[z+1]<<8)|pal[z+2],v;
     memcpy(&v,dst+at+j*4,4);assert(v==expected);++slots;}
   }
   assert(!xbox_Index8Source(dst,cap-1,indices,n,pal,entries,w,h,&p));
   assert(!xbox_Index8Source(dst+1,cap,indices,n,pal,entries,w,h,&p));
   assert(!xbox_Index8Source(dst,cap,dst+cap-1,n,pal,entries,w,h,&p));
   assert(!xbox_Index8Source(dst,cap,indices,n,dst-1,entries,w,h,&p));
 }
 XboxIndex8Plan p;assert(!xbox_Index8Plan(0,64,0,16,&p)&&!xbox_Index8Plan(63,64,4032,16,&p)&&!xbox_Index8Plan(2048,64,131072,16,&p));
 assert(!xbox_Index8Plan(64,64,4095,16,&p)&&!xbox_Index8Plan(64,64,4096,17,&p)&&!xbox_Index8Plan(64,64,4096,16,NULL));
 assert(xbox_Index8Plan(64,64,4096,16,&p)&&p.p8_pages==2&&p.base_pages==4);
 assert(xbox_Index8Plan(64,32,2048,256,&p)&&p.p8_pages==1&&p.base_pages==2);
 assert(accepted>0&&compared>15000000);printf("exact storage %u plans, %u positive, %u index bytes, %u palette words; guarded invalid/alias/fill paths\n",trials,accepted,compared,slots);
}
