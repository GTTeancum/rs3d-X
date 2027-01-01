// Actual paired F4/F2 production staging, packet encoding and stock guest pixels.
#include "xbox/nv2a_draw.h"
#include <windows.h>
#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <xboxkrnl/xboxkrnl.h>
#include <string.h>
#include <stdint.h>
enum {W=640,H=480,P=W*H,MAX=4095,CAP=MAX*4,CASES=9};
volatile uint32_t xbox_compact_receipt[32],xbox_compact_failure[8];
unsigned fixturePoisonArray;
bool fixtureCpuMath(uint32_t*,uint32_t*,uint32_t*);
bool fixtureRefOpen(void),fixtureRefDraw(const D3DTLVERTEX*,uint32_t,const XboxNvState*,const XboxNvTexture*);
void fixtureRefClose(void),fixtureRefetch(void),fixtureInspectShader(bool);
uint32_t fixtureUsed(void);
static unsigned pass,scene,first,adam,armed,expected_ref,fmt_seen,fmt_expected,off_seen,packed_calls,packed_n;
static uint32_t refwords[CAP+32][8],gold[P],prior[P];
static D3DTLVERTEX bulk[MAX];
static XboxNvTexture linear,swiz;static uint8_t bitmap[8*8*4];
static void bad(unsigned n,unsigned i,unsigned a,unsigned b){
 volatile uint32_t *f=xbox_compact_failure;f[0]=scene;f[1]=pass;f[2]=n;f[3]=i;f[4]=a;f[5]=b;f[6]=first;f[7]=adam;
 xbox_compact_receipt[30]=n;xbox_compact_receipt[31]=0x4641494c;for(;;)Sleep(1000);
}
#define OK(x,n) do{if(!(x))bad(n,0,0,1);}while(0)
#define EQ(x,y,n,k) do{unsigned uu_=(x),vv_=(y);if(uu_!=vv_)bad(n,k,uu_,vv_);}while(0)
static unsigned field(unsigned i){switch(i){case 0:return 0;case 3:return 1;case 4:return 2;case 9:return 3;default:bad(1,i,0,0);return 0;}}
void fixtureFormat(unsigned ref,unsigned i,uint32_t h,uint32_t v){
 unsigned slot=field(i),bytes=ref?40:32,size=i==9&&!ref?2:4;
 unsigned kind=i==3||i==4?NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_UB_D3D:NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F;
 OK(armed&&ref==expected_ref&&fmt_expected&&!(fmt_seen&(1u<<slot)),2);
 EQ(h,0x40000u|(NV097_SET_VERTEX_DATA_ARRAY_FORMAT+i*4),3,i);
 EQ(v,kind|(size<<4)|(bytes<<8),4,i);fmt_seen|=1u<<slot;++xbox_compact_receipt[9];
}
void fixtureOffset(unsigned ref,unsigned i,uint32_t h,uint32_t v,uint32_t base){
 unsigned f=field(i);static const unsigned off[2][4]={{0,16,28,20},{0,16,36,20}};
 OK(armed&&ref==expected_ref&&!(off_seen&(1u<<f)),5);off_seen|=1u<<f;
 EQ(h,0x40000u|(NV097_SET_VERTEX_DATA_ARRAY_OFFSET+4*i),6,i);EQ(v,base+(ref?40:32)*first+off[!!ref][f],7,i);
 OK(v<=0x03ffb000u,8);++xbox_compact_receipt[10];
}
void fixturePacked(unsigned ref,const void *data,unsigned n,unsigned stride,unsigned fog,unsigned start){
 OK(armed&&ref==expected_ref&&packed_calls++==0&&n==packed_n,9);first=start;
 EQ(stride,ref?40:32,10,0);EQ(fog,ref?36:28,11,0);OK(start+n<=CAP,12);
 if(scene==0)return; // the first independent shader probe intentionally includes poisoned Z/W
 const unsigned char *p=data;OK(adam+n<=CAP+32,13);
 for(unsigned j=0;j<n;++j,p+=stride){uint32_t v[8];memcpy(v,p,28);memcpy(v+7,p+fog,4);
  if(ref){const uint32_t *uv=(const uint32_t*)(const void*)(p+20);EQ(uv[2],0,14,j);EQ(uv[3],0x3f800000u,15,j);memcpy(refwords[adam+j],v,32);}
  else for(unsigned k=0;k<8;++k)EQ(v[k],refwords[adam+j][k],16,j*8+k);
 }adam+=n;xbox_compact_receipt[ref?11:12]+=n;
}
static XboxNvState state0(void){return (XboxNvState){.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,.rgba_write_mask=15,.scissor={0,0,W,H}};}
static void draw(unsigned ref,const D3DTLVERTEX *v,unsigned n,const XboxNvState *s,const XboxNvTexture *t,bool fullfmt){
 armed=1;expected_ref=ref;fmt_expected=fullfmt;fmt_seen=off_seen=packed_calls=0;packed_n=n;
 OK(ref?fixtureRefDraw(v,n,s,t):xbox_NvDrawTL(v,n,s,t),17);armed=0;
 EQ(fmt_seen,fullfmt?15:0,18,0);EQ(off_seen,15,19,0);EQ(packed_calls,1,20,0);++xbox_compact_receipt[ref?3:4];
}
static void quad(D3DTLVERTEX v[6],bool varied,bool plain){
 const float x[]={0,W,0,W,W,0},y[]={0,0,H,0,H,H},u[]={-0.375f,1.25f,-.125f,1.25f,1.5f,-.125f},
  t[]={-.25f,.125f,1.375f,.125f,1.25f,1.375f},r[]={.625f,1.875f,.75f,1.875f,1.125f,.75f};
 const uint32_t c[]={0xffff6040,0xff8090ff,0xff40ef80,0xff8090ff,0xffdf7050,0xff40ef80},f[]={0x08000000,0xd8000000,0x58000000,0xd8000000,0xfb000000,0x58000000};
 for(unsigned i=0;i<6;++i)v[i]=(D3DTLVERTEX){x[i],y[i],.5f,varied?r[i]:1.0f,plain?0xffffffff:c[i],f[i],u[i],t[i]};
}
static void poison_current(void){
 uint32_t *p=pb_begin();pb_push(p++,NV097_SET_VERTEX_DATA4F_M+16*9,4);
 *p++=0x3e800000u;*p++=0x3f000000u;*p++=0x3f800000u;*p++=0;pb_end(p);
}
static void scan(const uint32_t *p,unsigned pitch,bool current){
 OK(p&&pitch==W*4,21);const volatile uint32_t *v=p;unsigned differences=0,painted=0;
 for(unsigned i=0;i<P;++i){uint32_t z=v[i];if(scene==0){
   unsigned x=i%W;uint32_t want=x<160?0x00ff00ffu:x<480?0xff00ff00u:0xff182d45u;EQ(z,want,22,i);
  }else if(!pass&&current){
   gold[i]=z;if((scene==3||scene==4||scene==6)&&z!=prior[i])++differences;if(z!=0xff182d45u)++painted;
  }else EQ(z,gold[i],23,i);}
 if(!scene)xbox_compact_receipt[current?14:15]+=P;
 else{ xbox_compact_receipt[current?5:6]+=P;if(!pass&&current){
   OK(painted>10000,24);if(scene==3||scene==4||scene==6){OK(differences>1000,25);++xbox_compact_receipt[18];}
   memcpy(prior,gold,sizeof gold);
  }}
}
static void show(void){uint32_t pitch=0;const uint32_t *a=xbox_NvReadBack(&pitch);scan(a,pitch,true);
 unsigned bus=(uint32_t)MmGetPhysicalAddress((void*)a),before=pb_get_vbl_counter();OK(xbox_NvPresent(),26);
 bool found=false;for(unsigned i=0;i<48;++i){unsigned l=pb_get_vbl_counter(),crt=VIDEOREG(0x00600800u)&0x03ffffffu,h=pb_get_vbl_counter();
  if(l==h&&l!=before&&(uint32_t)(l-before)<0x80000000u&&crt==bus){found=true;break;}pb_wait_for_vbl();}
 OK(found,27);++xbox_compact_receipt[7];pitch=0;const uint32_t *s=xbox_NvReadPresented(&pitch);OK(a==s,28);scan(s,pitch,false);
}
static void probe(void){
 D3DTLVERTEX v[6];quad(v,false,true);XboxNvState s=state0();s.scissor[2]=160;scene=0;
 OK(xbox_NvBegin(0xff182d45u),29);fixtureInspectShader(true);fixturePoisonArray=1;
 draw(1,v,6,&s,NULL,true);fixturePoisonArray=0; // actual F4 array: Z=1,W=0 → opaque components distinguishable
 s.scissor[0]=160;fixtureRefetch();poison_current();draw(0,v,6,&s,NULL,true);
 s.scissor[0]=320;poison_current();draw(0,v,6,&s,NULL,false);show();fixtureInspectShader(false);
 ++xbox_compact_receipt[13];
}
static void texinit(void){for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x){unsigned j=(y*8+x)*4;
 bitmap[j]=13+27*x+3*y;bitmap[j+1]=19+23*y+2*x;bitmap[j+2]=((17*x)^(31*y))&255;bitmap[j+3]=255;}
 OK(xbox_NvTextureCreate(&linear,7,5,bitmap,32)&&!linear.swizzled,30);
 OK(xbox_NvTextureCreate(&swiz,8,8,bitmap,32)&&swiz.swizzled,31);
}
int main(void){
 volatile uint32_t *r=xbox_compact_receipt;r[0]=0x43555631;
 uint32_t modes=0,values=0,exc=0;OK(fixtureCpuMath(&modes,&values,&exc),41);OK((modes==8||modes==16)&&values==modes*4*59&&(exc&0x20)&&(exc&0x08),42);
 r[24]=modes;r[25]=values;r[26]=values*8;r[27]=1;
 OK(xbox_NvInitPictures()&&fixtureRefOpen(),32);texinit();probe();
 for(scene=1;scene<=CASES;++scene){for(pass=0;pass<2;++pass){
  unsigned ref=!pass;adam=0;OK(xbox_NvBegin(0xff182d45u),33);
  D3DTLVERTEX v[6];quad(v,scene>=3,scene!=1&&scene!=7);XboxNvState s=state0();const XboxNvTexture *t=NULL;
  if(scene>=2&&scene<=7){t=scene<=4?&linear:&swiz;s.color=scene==7?XBOX_NV_MODULATE:XBOX_NV_TEXTURE;s.alpha=XBOX_NV_TEXTURE;
   s.clamp_u=s.clamp_v=scene<=4;s.linear_filter=scene==4||scene==6||scene==7;
   if(scene==7){s.fog=true;s.fog_argb=0xff23a75cu;}
  }else if(scene==8){s.fog=true;s.fog_argb=0xffcce508;}
  // An out-of-bounds request must be refused before touching the real arena
  // or our packet observer. Degenerate tail geometry still goes to the GPU.
  OK(!(ref?fixtureRefDraw(v,4098,&s,t):xbox_NvDrawTL(v,4098,&s,t)),34);++r[16];
  if(scene==9){for(unsigned j=0;j<MAX;++j){bulk[j]=v[j%6];bulk[j].sx=-6;bulk[j].sy=-6;}
   for(unsigned k=0;k<4;++k){draw(ref,bulk,MAX,&s,t,k==0);EQ(first,k*MAX,35,k);EQ(fixtureUsed(),(k+1)*MAX,36,k);}
   draw(ref,v,6,&s,t,false);EQ(first,0,37,0);EQ(fixtureUsed(),6,38,0);++r[17];
  }else draw(ref,v,6,&s,t,true);
  show();++r[2];}++r[1];}
 EQ(r[11],r[12],39,0);r[19]=40;r[20]=32;r[21]=CAP*40;r[22]=CAP*32;
 xbox_NvTextureDestroy(&linear);xbox_NvTextureDestroy(&swiz);fixtureRefClose();OK(xbox_NvShutdown(),40);r[23]=1;r[31]=0x50415353u;for(;;)Sleep(1000);
}
