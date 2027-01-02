// A same-guest renderer comparison on the real native 1280x720 CRT. All
// triangles/colors are generated algebraically here; no donor data is read.
#include <windows.h>
#include <hal/video.h>
#include <xboxkrnl/xboxkrnl.h>
#include <bgfx/c99/bgfx.h>
#include <string.h>
#include "bgfx_glue/modern.h"
#include "xbox/nv2a_draw.h"
#include "xbox/modern_submit.h"
#include "xbox/hd720_device.h"
#include "xbox/hd720_sdk.h"
#include "xbox/hd720_slots.h"
enum{NX=12,NY=8,TRIS=2*NX*NY,N=3*TRIS,MAX_ROWS=TRIS*21,PIXELS=1280*720};
volatile uint32_t xbox_inside_gpu_receipt[30];
#define R xbox_inside_gpu_receipt
#define FAIL(x) do{R[28]=(x);R[29]=0x4641494cu;for(;;)Sleep(1000);}while(0)
#define REQ(a,n) do{if(!(a))FAIL(n);}while(0)
static ModernVert rows[N];static ModernDraw draws[2];static D3DTLVERTEX sent[MAX_ROWS];static XboxNvState states[16];static uint32_t span[16],expected[PIXELS],seen,packets,readrow,readpacket,side,hits[2][8];
bool xip_gpu_submit_ref(const ModernVert*,uint32_t,const ModernDraw*,uint32_t,XboxModernTextureResolver,void*,XboxModernSubmitStats*);
bool xip_gpu_submit_new(const ModernVert*,uint32_t,const ModernDraw*,uint32_t,XboxModernTextureResolver,void*,XboxModernSubmitStats*);
void xip_gpu_note(unsigned mask,unsigned inside){REQ(inside<2&&mask<8,1);++hits[inside][mask];}
bool xip_gpu_submit_hooked(const ModernVert*,uint32_t,const ModernDraw*,uint32_t,XboxModernTextureResolver,void*,XboxModernSubmitStats*);
static bool state_same(const XboxNvState*a,const XboxNvState*b){return a->color==b->color&&a->alpha==b->alpha&&a->depth==b->depth&&a->blend==b->blend&&a->cull==b->cull&&a->rgba_write_mask==b->rgba_write_mask&&a->depth_write==b->depth_write&&a->linear_filter==b->linear_filter&&a->clamp_u==b->clamp_u&&a->clamp_v==b->clamp_v&&a->alpha_test==b->alpha_test&&a->fog==b->fog&&a->fog_argb==b->fog_argb&&!memcmp(a->scissor,b->scissor,sizeof a->scissor);}
static void xip_gpu_compare(const D3DTLVERTEX*v,uint32_t n,const XboxNvState*s,const XboxNvTexture*t){
    REQ(v&&n&&n%3==0&&s&&!t&&readpacket<packets&&readrow<=seen&&n<=seen-readrow&&span[readpacket]==n,4);
    REQ(!memcmp(sent+readrow,v,n*sizeof *v)&&state_same(states+readpacket,s),5);readrow+=n;++readpacket;
}
// Used *only* by a separately linked hook twin after all genuine scanouts.
// It certifies actual positive hits on the same input and exact emitted rows.
bool xip_gpu_shadow_draw(const D3DTLVERTEX*v,uint32_t n,const XboxNvState*s,const XboxNvTexture*t){
    REQ(side==2,24);xip_gpu_compare(v,n,s,t);return true;
}
// An observing wrapper, NOT a substitute packet sink: both arms issue every
// original TL row to the real driver, with identical state and transaction order.
bool xip_gpu_draw(const D3DTLVERTEX*v,uint32_t n,const XboxNvState*s,const XboxNvTexture*t){
    REQ(v&&n&&n%3==0&&s&&!t,2);if(!side){REQ(packets<16&&seen<=MAX_ROWS&&n<=MAX_ROWS-seen,3);span[packets]=n;states[packets]=*s;memcpy(sent+seen,v,n*sizeof *v);seen+=n;++packets;}
    else{REQ(side==1,25);xip_gpu_compare(v,n,s,t);}
    return xbox_NvDrawTL(v,n,s,t);
}
static ModernVert corner(unsigned i,unsigned j,unsigned seq){unsigned id=j*(NX+1)+i;float w=1.0f+(float)(id%5)*.125f;int x=(int)i*113-38,y=(int)j*100-23;ModernVert z={0};z.row=-1;z.tl=(D3DTLVERTEX){.sx=(float)x*w,.sy=(float)y*w,.sz=.25f+(float)(id%7)*.015625f,.rhw=w,.color=0xff000000u|((seq*11271u+id*0x154d3u+0x21416u)&0x00ffffffu),.specular=0x97120000u+seq,.tu=(float)(seq%17)/16.0f,.tv=(float)(id%19)/16.0f};return z;}
static void geom(void){unsigned k=0;for(unsigned y=0;y<NY;y++)for(unsigned x=0;x<NX;x++){
    unsigned xy[6][2]={{x,y},{x+1,y},{x+1,y+1},{x,y},{x+1,y+1},{x,y+1}};for(unsigned h=0;h<6;h++,k++)rows[k]=corner(xy[h][0],xy[h][1],k);
}REQ(k==N,6);for(unsigned i=0;i<2;i++){ModernDraw d={0};d.state=BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A;d.texture=UINT16_MAX;d.clipSpace=1;d.scissor[2]=1280;d.scissor[3]=720;d.pixel[0]=d.pixel[2]=1;d.fog=1;d.fogColor=i?0x3a5371:0x91384a;d.fogZ[0]=i?.09f:.11f;d.fogZ[1]=i?183.0f:157.0f;d.first=i*(N/2);d.count=N/2;draws[i]=d;}}
static const volatile uint32_t* actual(void){uint32_t pitch;const uint32_t*p=xbox_NvReadPresented(&pitch);pb_present_ring_receipt pr;REQ(p&&pitch==5120&&pb_get_present_ring_receipt(&pr)&&pr.running&&!pr.debug,7);REQ((uint32_t)MmGetPhysicalAddress((void*)p)==pr.scanout_bus,8);return p;}
static void finish(unsigned which){REQ(xbox_NvEndExtra(),9);XboxHdPresentStats a=xbox_NvHdStats();modern_Flip();REQ(xbox_NvHdQuiesce(),10);XboxHdPresentStats b=xbox_NvHdStats();REQ(b.issued==a.issued+1&&b.retired==a.retired+1,11);++R[14];R[15+which]=b.last_bus;}
int main(void){R[0]=0x58495047u;R[1]=4;R[29]=0x4c495645u;REQ(XVideoGetEncoderSettings()&VIDEO_MODE_720P,12);xbox_HdSetDomain(false);REQ(modern_Init(640,480,32,0,0,1,0),13);xbox_HdSetDomain(true);REQ(modern_SetMode(640,480,32,0,0,1)&&xbox_HdIsMission(),14);geom();XboxModernSubmitStats sr[3];const uint32_t clear=0xff092231u,poison=0xffe0a3d1u;
// modern_SetMode starts front at 0; each actual modern_Flip toggles it.
for(unsigned phase=0;phase<3;phase++){unsigned back=1u^(phase&1u);if(phase==1){REQ(xbox_NvBeginPicture(back,true,poison),15);finish(1);const volatile uint32_t*p=actual();for(unsigned i=0;i<PIXELS;i++)if(p[i]!=poison)FAIL(16);R[18]=PIXELS;continue;}
    side=(phase==2);REQ(xbox_NvBeginPicture(back,true,clear),17);bool ok=side?xip_gpu_submit_new(rows,N,draws,2,NULL,NULL,sr+side):xip_gpu_submit_ref(rows,N,draws,2,NULL,NULL,sr+side);REQ(ok,18);finish(phase);const volatile uint32_t*p=actual();uint32_t hash=2166136261u,changed=0,left=0,right=0;for(unsigned y=0;y<720;y++)for(unsigned x=0;x<1280;x++){unsigned i=1280*y+x;uint32_t v=p[i];hash=(hash^v)*16777619u;if(v!=clear){++changed;left+=x<160;right+=x>=1120;}if(!side)expected[i]=v;else if(v!=expected[i]){R[23]=i;R[24]=expected[i];R[25]=v;FAIL(19);}}
    REQ(changed>100000&&left>1000&&right>1000,20);R[2+side]=hash;R[4+side]=changed;R[20]=left;R[21]=right;
}
REQ(!memcmp(sr,sr+1,sizeof *sr)&&packets==readpacket&&seen==readrow&&sr[0].inputTriangles==TRIS,21);
// Three real flips and the ordinary candidate CRT are complete. A separate
// instrumented translation witnesses actual hits and matches every saved packet.
side=2;readrow=readpacket=0;REQ(xip_gpu_submit_hooked(rows,N,draws,2,NULL,NULL,sr+2),26);
REQ(!memcmp(sr,sr+2,sizeof *sr)&&packets==readpacket&&seen==readrow,27);R[26]=readpacket;R[27]=readrow;
uint32_t partial=0;for(unsigned m=1;m<7;m++)partial+=hits[1][m];REQ(partial&&hits[1][7]&&sr[0].outputTriangles*3==seen&&R[14]==3&&R[2]==R[3],22);R[6]=PIXELS;R[7]=seen;R[8]=packets;R[9]=partial;R[10]=hits[1][7];R[11]=sr[0].inputTriangles;R[12]=sr[0].outputTriangles;R[13]=sr[0].clippedAway;R[19]=1;modern_Shutdown();pb_present_ring_receipt end;REQ(pb_get_present_ring_receipt(&end)&&!end.running,23);R[22]=1;__asm__ volatile("":::"memory");R[29]=0x50415353u;for(;;)Sleep(1000);}
