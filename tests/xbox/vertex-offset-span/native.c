// Independently inspect actual encoded DMA offsets, framebuffer and physical scanout.
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <stdint.h>
#include <string.h>
#include "xbox/nv2a_draw.h"
enum { W=640,H=480,P=W*H,CAP=16380 };
#if defined(RS3D_NV2A_COMPACT_NATIVE_UV)
enum { TEST_NATIVE_STRIDE=32,TEST_FOG_OFFSET=28,TEST_UV_COMPONENTS=2 };
#else
enum { TEST_NATIVE_STRIDE=40,TEST_FOG_OFFSET=36,TEST_UV_COMPONENTS=4 };
#endif
static const uint32_t bg=0xff0b1329u;
volatile uint32_t xbox_offset_receipt[24],xbox_offset_failure[8];
unsigned fixtureVariant,fixtureMode;static unsigned scene,step,seen;
static uint32_t gold[P];static D3DTLVERTEX v[4095];static XboxNvTexture tex;
void fixtureBad(unsigned line,unsigned at,uint32_t got,uint32_t want){
 volatile uint32_t*f=xbox_offset_failure;f[0]=line;f[1]=scene;f[2]=fixtureVariant;f[3]=step;f[4]=fixtureMode;f[5]=at;f[6]=got;f[7]=want;
 xbox_offset_receipt[23]=0x4641494cu;for(;;)Sleep(1000);
}
#define EQ(a,b,line,at) do{uint32_t aa=(uint32_t)(a),bb=(uint32_t)(b);if(aa!=bb)fixtureBad(line,at,aa,bb);}while(0)
#define OK(a,l) EQ(!!(a),1,l,0)
static uint32_t method(unsigned m){return 0x00040000u|m;}
static const unsigned modeA[]={0,0,1,2,3,4,5,0},modeB[]={0,1,2,0,0};
static unsigned jobs(void){return scene?5:8;}
void fixtureTrace(const uint32_t *first,const uint32_t *end,const void *v0,unsigned stride,
                  unsigned valid,unsigned hit,unsigned lookups,unsigned start,unsigned fog,unsigned uv){
 volatile uint32_t*r=xbox_offset_receipt;static const unsigned fields[]={0,3,4,9};
 const unsigned ofs[]={0,16,TEST_FOG_OFFSET,20};EQ(stride,TEST_NATIVE_STRIDE,4,0);EQ(fog,ofs[2],5,2);EQ(uv,ofs[3],6,3);EQ(valid,step!=0,7,step);
 unsigned expectedStart=scene?(step<4?4095u*step:0):6u*step;
 EQ(start,expectedStart,8,step);EQ(seen,0,9,step);++seen;
 unsigned can=(fixtureMode<=1)&&valid;EQ(hit,fixtureVariant&&can,10,step);
 const unsigned expectedLookups=fixtureMode==2?2:fixtureMode>=4?4:0;
 EQ(lookups,expectedLookups,11,step);r[6+fixtureVariant]+=lookups;r[8]+=can;
 EQ(end-first,valid?8:16,12,step);unsigned n=0;
 for(unsigned i=0;i<4;++i){unsigned idx=fields[i];if(!valid){
   EQ(first[n++],method(NV097_SET_VERTEX_DATA_ARRAY_FORMAT+4*idx),13,i);
   unsigned ty=i==1||i==2?NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_UB_D3D:NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F;
   EQ(first[n++],(stride<<8)|((idx==9?TEST_UV_COMPONENTS:4u)<<4)|ty,14,i);++r[5];
  }
  EQ(first[n++],method(NV097_SET_VERTEX_DATA_ARRAY_OFFSET+4*idx),15,i);
  EQ(first[n++],(uint32_t)MmGetPhysicalAddress((void*)((uintptr_t)v0+ofs[i])),16,i);++r[4];
 }
 ++r[1];if(hit)++r[2];else ++r[3];if(!fixtureVariant)r[9]+=hit;
 if(scene&&step==4)++r[11];
}
static void bounds(unsigned k,float*x0,float*x1,float*y0,float*y1){
 *x0=16+72*k;*x1=*x0+57;*y0=40+((k&1)*20);*y1=410-((k&1)*20);
}
static void draw(unsigned k){
 volatile uint32_t*r=xbox_offset_receipt;step=k;fixtureMode=scene?modeB[k]:modeA[k];seen=0;
 unsigned count=scene&&k<4?4095:6;
 XboxNvState s={.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,.rgba_write_mask=15,.scissor={0,0,W,H}};
 if(k%3){s.color=XBOX_NV_MODULATE;s.alpha=XBOX_NV_TEXTURE;s.clamp_u=s.clamp_v=true;s.linear_filter=(k&1)!=0;}
 if(k%3==2){s.fog=true;s.fog_argb=0xff33a86cu;}
 uint32_t c=0xff000000u|((57u+17*k)<<16)|((211u-14*k)<<8)|(65+19*k);
 float x0,x1,y0,y1;bounds(k,&x0,&x1,&y0,&y1);
 for(unsigned i=0;i<count-6;++i)v[i]=(D3DTLVERTEX){x0,y0,.35f,1,c,0,0,0};
 float xx[6]={x0,x1,x0,x1,x1,x0},yy[6]={y0,y0,y1,y0,y1,y1};
 for(unsigned i=0;i<6;++i){unsigned u=xx[i]!=x0,w=yy[i]!=y0;
  v[count-6+i]=(D3DTLVERTEX){xx[i],yy[i],.35f,1,c,(uint32_t)(90+120*w)<<24,(u?0.88f:0.07f),(w?0.85f:0.11f)};
 }
 if(!k || k+1==jobs()){
  XboxNvState bad=s;bad.scissor[2]=0;OK(!xbox_NvDrawTL(v,count,&bad,&tex),17);
  float old=v[count-1].rhw;v[count-1].rhw=0;OK(!xbox_NvDrawTL(v,count,&s,&tex),18);v[count-1].rhw=old;
  OK(!xbox_NvDrawTL(v,count-1,&s,&tex),19);OK(!xbox_NvDrawTL(v,4098,&s,&tex),20);r[10]+=4;EQ(seen,0,21,0);
 }
 OK(xbox_NvDrawTL(v,count,&s,k%3?&tex:NULL),22);EQ(seen,1,23,k);r[16+fixtureVariant]+=count;
}
static void witness(const uint32_t *buf,uint32_t pitch,bool current){
 volatile uint32_t*r=xbox_offset_receipt;OK(buf&&pitch==W*4,24);const volatile uint32_t*p=buf;
 EQ(p[0],bg,25,0);EQ(p[P-1],bg,26,P-1);
 for(unsigned j=0;j<jobs();++j){float x0,x1,y0,y1;bounds(j,&x0,&x1,&y0,&y1);unsigned a=((unsigned)y0+23)*W+(unsigned)x0+5,b=((unsigned)y1-26)*W+(unsigned)x1-7;
  OK(p[a]!=bg&&p[b]!=bg,27);if(j%3)OK(p[a]!=p[b],28);EQ(p[a-7],bg,29,a-7);
 }
 for(unsigned i=0;i<P;++i){uint32_t val=p[i];if(current&&!fixtureVariant)gold[i]=val;else EQ(val,gold[i],30,i);}
 r[current?13:14]+=P;
}
static void frame(void){
 volatile uint32_t*r=xbox_offset_receipt;OK(xbox_NvBegin(bg),31);for(unsigned k=0;k<jobs();++k)draw(k);
 uint32_t pitch=0;const uint32_t *p=xbox_NvReadBack(&pitch);witness(p,pitch,true);uint32_t bus=(uint32_t)MmGetPhysicalAddress((void*)p),start=pb_get_vbl_counter();
 OK(xbox_NvPresent(),32);bool selected=false;for(unsigned i=0;i<48;++i){uint32_t a=pb_get_vbl_counter(),b=VIDEOREG(0x00600800u)&0x03ffffffu,c=pb_get_vbl_counter();
  if(a==c&&a!=start&&(uint32_t)(a-start)<0x80000000u&&b==bus){selected=true;break;}pb_wait_for_vbl();}
 OK(selected,33);pitch=0;const uint32_t *sh=xbox_NvReadPresented(&pitch);OK(sh==p,34);witness(sh,pitch,false);++r[12];
}
int main(void){volatile uint32_t*r=xbox_offset_receipt;r[0]=0x56535031u;OK(xbox_NvInitPictures(),35);
 uint8_t rgba[8*8*4];for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x){unsigned b=(y*8+x)*4;rgba[b]=35+x*25;rgba[b+1]=31+y*27;rgba[b+2]=25+(x^y)*26;rgba[b+3]=255;}
 OK(xbox_NvTextureCreate(&tex,8,8,rgba,32),36);
 for(scene=0;scene<2;++scene)for(fixtureVariant=0;fixtureVariant<2;++fixtureVariant)frame();
 xbox_NvTextureDestroy(&tex);OK(xbox_NvShutdown(),37);r[15]=1;
 static const uint32_t expected[18]={0x56535031,26,6,20,104,16,12,12,12,0,32,2,4,1228800,1228800,1,16434,16434};
 for(unsigned i=0;i<18;++i)EQ(r[i],expected[i],38,i);
#if defined(RS3D_NV2A_COMPACT_NATIVE_UV)
 r[18]=TEST_NATIVE_STRIDE;r[19]=TEST_UV_COMPONENTS;
#endif
 r[23]=0x50415353u;for(;;)Sleep(1000);
}
