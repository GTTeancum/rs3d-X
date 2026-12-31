// Compare native geometry traversal for synthetic valid, planar display-list polygons.
#include <stdio.h>
static unsigned long long visstat[6]; // test shadow only: poly lookups, plane passes, edges, cuts, new bits, negative-near overrides
#include "bgfx_glue/modern_exec.c"
#include "xbox/modern_clip.h"
#include "xbox/modern_state.h"
D3DState g_menuScaleD3D;
ModernOptions g_modernOptions={.filter=MODERN_FILTER_ORIGINAL};
int modern_TexColor(u16 tex,f32 u,f32 v,f32 rgb[3]){(void)tex;(void)u;(void)v;(void)rgb;abort();}
// Host x86-64 keeps the target fld/fistp-to-int32 rounding semantics; the
// real Xbox fixture instead links the existing NXDK/i386 legacy_x87.S.
long xbox_lrint(double x){int32_t n;__asm__ volatile("fldl %1; fistpl %0":"=m"(n):"m"(x):"st");return n;}
long xbox_lrintf(float x){int32_t n;__asm__ volatile("flds %1; fistpl %0":"=m"(n):"m"(x):"st");return n;}
static unsigned seed=619021u;
static unsigned rnd(void){seed=seed*1664525u+1013904223u;return seed;}
static float unit(unsigned n){return ((int)(rnd()%(2u*n+1u))-(int)n)*(1.0f/128.0f);}
static void wr(const void *p,size_t n){if(n && fwrite(p,1,n,stdout)!=n)abort();}
static void word(unsigned n){wr(&n,sizeof n);}
int main(void){
 const u16 idx[]={0,1,2,3}; const float corners[4][2]={{-1,-1},{1,-1},{1,1},{-1,1}};
 unsigned accepted[2]={0},empty[2]={0},verts[2]={0},postclip=0,declines=0;
 s_verts=calloc(MAX_VERTS,sizeof *s_verts); if(!s_verts)return 1;
 g_menuScaleD3D.width=640;g_menuScaleD3D.modeHeight=480;g.viewport[2]=640;g.viewport[3]=480;
 g.halfW=320;g.halfH=240;g.screenX=320;g.screenY=240;g.zNear=.25f;g.zFar=128;g.depthNear=.25f;
 g.uv.uScale=.5f;g.uv.vScale=1;g.uv.uBias=.25f;g.uv.vBias=.125f;g.flatColor=0x7f5c9ac1u;
 g.zTest=1;g.zWrite=1;g.fogStartZ=.125f;g.fogEndZ=.875f;g.fogScale=220;g.fogColor=0xff234567u;
 g.cull=CULL_NONE;g.blend=BLEND_OFF;g.fixedZ=.4375f;g.fixedRhw=.625f;s_polyRow=-1;s_needView=0;
 s_clipMatrix.m[0]=s_clipMatrix.m[5]=s_clipMatrix.m[10]=s_clipMatrix.m[15]=1;
 for(unsigned seq=0;seq<16000;seq++){
  const unsigned test=seq>>1; const unsigned n=3+(test&1u),fixed=seq&1u;
  g.fixedDepth=fixed;g.fogOn=(test>>1)&1;g.textured=(test>>2)&1;g.texture=g.textured?17:0;
  g.depthScale=(test&8)?.7f:0;g.colorSource=g.alphaSource=g.alphaTest=0;
  s_clipMatrix.m[14]=(test&16)?.15625f:0; // positive homogeneous w throughout the test domain
  float xy[2]={unit(245),unit(245)}, size[2]={.125f+(rnd()%160)/128.0f,.125f+(rnd()%160)/128.0f};
  float z=.5f+unit(145),t[2]={unit(96),unit(96)};
  if(test%11==0){xy[0]=xy[1]=0;size[0]=size[1]=.25f;z=.5f;t[0]=t[1]=0;}
  if(test%13==0){xy[0]=1;xy[1]=0;size[0]=.75f;size[1]=.5f;z=.375f;t[0]=-.75f;t[1]=-.125f;}
  if(test%17==0){xy[0]=-1.25f;xy[1]=.875f;z=0;t[0]=.625f;t[1]=-.5f;}
  if(test%29==0){xy[0]=xy[1]=.5f;size[0]=size[1]=.5f;z=1;t[0]=t[1]=0;}
  float xyz[12];for(unsigned i=0;i<4;i++){float dx=corners[i][0]*size[0],dy=corners[i][1]*size[1]; xyz[3*i]=xy[0]+dx;xyz[3*i+1]=xy[1]+dy;xyz[3*i+2]=(z+dx*t[0])+dy*t[1];}
  // Original Classify suppresses side bits on a near vertex. Both true near
  // intersections of this triangle have x=2.25, so RIGHT must become active.
  if(test%67==0 && n==3){const float near_right[12]={0,0,.75f, 3,0,-.25f, 0,.75f,.75f, 0,0,0};memcpy(xyz,near_right,sizeof xyz);s_clipMatrix.m[14]=0;}
  Transform(xyz,4,1);for(unsigned i=0;i<4;i++){s_verts[i].tl.color=rnd();s_verts[i].tl.specular=rnd();s_verts[i].u=corners[i][0]*.25f;s_verts[i].v=corners[i][1]*.5f;}
  s_outCount=s_drawCount=0;if(n==4)DrawQuad(idx,g.textured,(test>>5)&1);else DrawPoly(idx,n,g.textured,(test>>5)&1);
  word(seq);word(s_outCount);word(s_drawCount);if(s_drawCount)accepted[fixed]++;else empty[fixed]++;verts[fixed]+=s_outCount;
  for(unsigned i=0;i<s_outCount;i++){wr(&s_out[i].tl,sizeof s_out[i].tl);wr(&s_out[i].row,sizeof s_out[i].row);}
  for(unsigned j=0;j<s_drawCount;j++){const ModernDraw *d=s_draws+j;wr(d,sizeof *d);XboxNvState state;word(xbox_ModernState(d,&state));for(unsigned k=0;k<d->count;k+=3){D3DTLVERTEX dst[XBOX_MODERN_CLIPPED_MAX];uint32_t num=0x12345678;bool ok=xbox_ModernClipTriangle(d,s_out+d->first+k,dst,&num);word(ok);word(num);if(!ok){declines++;continue;}if(num>XBOX_MODERN_CLIPPED_MAX)abort();wr(dst,num*sizeof *dst);postclip+=num;}}
 }
 fprintf(stderr,"ordinary/fixed grants=%u/%u empties=%u/%u vertices=%u/%u projected=%u declined=%u; polygon lookups=%llu fixed passes=%llu edges=%llu cuts=%llu newly discovered masks=%llu near Sides reads=%llu\n",accepted[0],accepted[1],empty[0],empty[1],verts[0],verts[1],postclip,declines,visstat[0],visstat[1],visstat[2],visstat[3],visstat[4],visstat[5]);
 free(s_verts);return !(accepted[0]&&accepted[1]&&empty[0]&&empty[1]&&postclip);
}
