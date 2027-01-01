// CPU-only changed-texel conversion and exact logical centers. No title/SDK.
#include "xbox/hd720_shell.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static uint32_t hash(uint32_t x){x=x*1664525u+1013904223u;return x^(x>>13);}
int main(void){
 enum{N=4301};uint8_t *n=malloc(N*4+32),*old=malloc(N*4+32),*same=malloc(N*4+32),*o=malloc(N*4+32);
 assert(n&&old&&same&&o);unsigned assertions=0,sparse=0;
 for(unsigned bpp=16;bpp<=32;bpp+=16)for(unsigned pat=0;pat<4;++pat){
   memset(old,0xa5,N*4+32);memset(n,0x5a,N*4+32);memset(o,0xd3,N*4+32);
   unsigned expect=0;
   for(unsigned i=0;i<N;i++){uint32_t a=hash(i),b=a;
     if(pat==1&&i%19==0)b^=0x1;else if(pat==2)b^=0x00501001;else if(pat==3&&bpp==32)b^=0x55000000;
     if(bpp==16){uint16_t wa=a,wb=b;memcpy(old+2*i,&wa,2);memcpy(n+2*i,&wb,2);expect+=wa!=wb;}
     else{memcpy(old+4*i,&a,4);memcpy(n+4*i,&b,4);expect+=((a^b)&0xffffff)!=0;}
   }
   memcpy(same,old,N*4+32);assert(xbox_HdDirtyRGBA(n,old,o,N,bpp)==expect);
   assert(xbox_HdDirtyRGBA(n,same,same,N,bpp)==expect);assert(!memcmp(o,same,N*4));assertions+=3;
   for(unsigned i=0;i<N;i++){uint32_t a=0,b=0;memcpy(&a,n+i*(bpp/8),bpp/8);memcpy(&b,old+i*(bpp/8),bpp/8);
     uint8_t rgb[4];if(bpp==16){unsigned r=(a>>11)&31,g=(a>>5)&63,bb=a&31;rgb[0]=(r*8)|(r/4);rgb[1]=(g*4)|(g/16);rgb[2]=(bb*8)|(bb/4);}
     else{rgb[0]=a>>16;rgb[1]=a>>8;rgb[2]=a;}
     rgb[3]=((a^b)&(bpp==16?0xffffu:0xffffffu))?255:0;
     assert(!memcmp(o+4*i,rgb,4));++assertions;
   }
   for(unsigned i=N*4;i<N*4+32;++i){assert(o[i]==0xd3&&same[i]==0xa5);++assertions;}sparse+=expect;
 }
 for(unsigned i=0;i<640;++i){unsigned p=xbox_HdLogicalCenter(i);assert(p<960&&((2*p+1)/3)==i);++assertions;}
 for(unsigned i=0;i<480;++i){unsigned p=xbox_HdLogicalCenter(i);assert(p<720&&((2*p+1)/3)==i);++assertions;}
 printf("PASS %u assertions; %u independently changed RGB pixels. Both legacy depths, all/none/sparse/high-byte-only, alias-safe reverse conversion, guards and pixel-center roundtrip. Host only.\n",assertions,sparse);
}
