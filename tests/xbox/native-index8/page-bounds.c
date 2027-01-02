// Additional test of exact buffer bounds on real protected host pages.
// No guessed pointers, no intervening readable suffix required for any input.
#define _GNU_SOURCE
#include <sys/mman.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "xbox/native_index8.h"
typedef struct {uint8_t*map,*data;size_t pagesize,mapped,n;} Guard;
static Guard make(size_t n,int end){
 size_t p=(size_t)sysconf(_SC_PAGESIZE),a=(n+p-1u)/p*p;
 uint8_t*m=mmap(NULL,a+2*p,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(m!=MAP_FAILED);
 assert(mprotect(m+p,a,PROT_READ|PROT_WRITE)==0);
 return(Guard){m,m+p+(end?a-n:0),p,a+2*p,n};
}
static void readonly(Guard g){assert(mprotect(g.map+g.pagesize,g.mapped-2*g.pagesize,PROT_READ)==0);}
static void drop(Guard g){assert(munmap(g.map,g.mapped)==0);}
static uint32_t swz(unsigned x,unsigned y,unsigned w,unsigned h){unsigned p=1,a=0;
 for(unsigned b=1;b<w||b<h;b*=2){if(b<w){if(x&b)a|=p;p*=2;}if(b<h){if(y&b)a|=p;p*=2;}}return a;}
int main(void){unsigned checks=0,rows=0;unsigned shapes[][2]={{64,64},{64,32},{16,128},{128,16},{256,128}};
 for(unsigned q=0;q<sizeof shapes/sizeof shapes[0];q++)for(unsigned pal=16;pal<=256;pal*=16)for(unsigned mask=0;mask<8;mask++){
  unsigned w=shapes[q][0],h=shapes[q][1],n=w*h;XboxIndex8Plan x;
  assert(xbox_Index8Plan(w,h,n,pal,&x));Guard i=make(n,mask&1),s=make(3*pal,mask&2),d=make(x.total,mask&4);
  for(unsigned k=0;k<n;k++)i.data[k]=(uint8_t)(k*37u+(k/w)*13u);for(unsigned k=0;k<3*pal;k++)s.data[k]=(uint8_t)(k*97u+89);
  readonly(i);readonly(s);assert(xbox_Index8Source(d.data,x.total,i.data,n,s.data,pal,w,h,&x));
  xbox_Index8Store(d.data,&x,w,h,i.data,s.data,pal);
  for(unsigned y=0;y<h;y++)for(unsigned z=0;z<w;z++){assert(d.data[swz(z,y,w,h)]==i.data[w*y+z]);++checks;}
  for(unsigned k=0;k<256;k++){unsigned j=(k<pal?k:0)*3;uint32_t a,v=0xff000000u|(s.data[j]<<16)|(s.data[j+1]<<8)|s.data[j+2];memcpy(&a,d.data+x.pal_at+k*4,4);assert(a==v);++checks;}
  drop(i);drop(s);drop(d);++rows;
 }
 printf("protected source/destination bounds: %u arms and %u exact bytes/words\n",rows,checks);
}
