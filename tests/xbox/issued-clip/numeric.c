// Pure CPU differential. Never grants an in-game certificate to arbitrary vertices.
#include "xbox/modern_submit.h"
#include "xbox/modern_clip.h"
#include "xbox/float_bits.h"
#include <string.h>
extern bool rs_issued_clip_reference(const D3DTLVERTEX*,uint32_t);
extern bool rs_issued_clip_checked(const D3DTLVERTEX*,uint32_t);
volatile uint32_t xbox_issued_numeric[12];
static void u32f(float *v,uint32_t b){memcpy(v,&b,4);}
static uint32_t mxread(void){uint32_t v;__asm__ volatile("stmxcsr %0":"=m"(v)::"memory");return v;}
static void mxwrite(uint32_t v){__asm__ volatile("ldmxcsr %0"::"m"(v):"memory");}
static uint16_t cwread(void){uint16_t x;__asm__ volatile("fnstcw %0":"=m"(x)::"memory");return x;}
static void cwwrite(uint16_t x){__asm__ volatile("fldcw %0"::"m"(x):"memory");}
static void reset(uint32_t mx){__asm__ volatile("fnclex":::"memory");mxwrite(mx);}
static uint32_t status(void){uint16_t v;__asm__ volatile("fnstsw %0":"=am"(v)::"memory");return ((uint32_t)v<<16)|(mxread()&0xffffu);}
static unsigned mode_mask(void){
    // FXSAVE, including the first-generation Pentium III: DAZ is not
    // universally supported. A zero architectural mask defaults to 0xffbf.
    _Alignas(16) unsigned char saved[512];uint32_t supported;
    __asm__ volatile("fxsave %0":"=m"(saved)::"memory");memcpy(&supported,saved+28,4);
    return supported?supported:0xffbfu;
}
static bool same(const D3DTLVERTEX*v,uint32_t n,uint32_t mx)
{
    // Restore the same x87 environment (including its non-exception status)
    // before each independent TU. Neither production validator changes controls.
    _Alignas(16) unsigned char xenv[64];reset(mx);
    __asm__ volatile("fnstenv %0; fldenv %0":"=m"(xenv)::"memory");
    const uint16_t c0=cwread();bool a=rs_issued_clip_reference(v,n);
    uint32_t f=status(),ctl=mxread()&~63u;uint16_t c1=cwread();
    __asm__ volatile("fldenv %0"::"m"(xenv):"memory");mxwrite(mx);
    bool b=rs_issued_clip_checked(v,n);uint32_t g=status(),ctl2=mxread()&~63u;
    if(a!=b||f!=g||ctl!=ctl2||ctl!=(mx&~63u)||c0!=c1||c1!=cwread())return false;
    ++xbox_issued_numeric[1];xbox_issued_numeric[2]+=a;xbox_issued_numeric[3]+=!a;
    xbox_issued_numeric[4]+=(f&0x00020002u)!=0;return true;
}
#define NEC(x) do{if(!(x)){fault=__LINE__;goto done;}}while(0)
unsigned rs_issued_numeric(void)
{
    static const uint32_t vals[]={0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,
       0x80800000,0x3f000000,0x3f7fffff,0x3f800000,0x3f800001,0x40000000,0xbf800000,
       0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f800001,0xff800101};
    const uint32_t original_mx=mxread(),mask=mode_mask();const uint16_t original_cw=cwread();
    unsigned fault=0;D3DTLVERTEX a[3];ModernVert vi[3];ModernDraw d={0};D3DTLVERTEX o[XBOX_MODERN_CLIPPED_MAX];
    xbox_issued_numeric[0]=0x434e554du;
    for(unsigned rc=0;rc<4;++rc)for(unsigned ftz=0;ftz<=1;++ftz)for(unsigned daz=0;daz<=1;++daz){
        if(daz&&!(mask&0x40u))continue;
        cwwrite((uint16_t)((original_cw&~0x0c00u)|0x003fu|(rc<<10)));
        unsigned cfg=(original_mx&~0xe07fu)|0x1f80u|(rc<<13)|(ftz<<15)|(daz<<6);
        for(unsigned seed=0;seed<2;++seed){const unsigned mx=cfg|(seed?0x21u:0);
            for(unsigned idx=0;idx<3;++idx)for(unsigned field=0;field<4;++field)
            for(unsigned j=0;j<sizeof vals/sizeof*vals;++j){
                // x/y are always finite, as in an actual successful clip. All
                // unusual W/Z or interpolated UVs still must have reference semantics.
                for(unsigned k=0;k<3;++k)a[k]=(D3DTLVERTEX){32.0f+k,48.0f,0.5f,1.0f,0,0,0.25f,-0.0f};
                float *p=field==0?&a[idx].rhw:field==1?&a[idx].sz:field==2?&a[idx].tu:&a[idx].tv;
                u32f(p,vals[j]);NEC(same(a,3,mx));
                if(idx){u32f(&a[0].sz,1);NEC(same(a,3,mx));}
                if(idx<2){u32f(&a[2].tu,0x7f800001u);NEC(same(a,3,mx));}
            }
            reset(mx);memset(vi,0,sizeof vi);d=(ModernDraw){0};d.clipSpace=1;
            d.pixel[0]=d.pixel[1]=320;d.pixel[2]=d.pixel[3]=240;
            for(unsigned k=0;k<3;++k){vi[k].row=-1;vi[k].tl=(D3DTLVERTEX){k?0.5f:-2.0f,k==2?0.6f:-0.5f,
                0.5f,1.0f,0xfffaed93,0xff000000,0,0};u32f(&vi[k].tl.tu,k?0x7f7fffff:0xff7fffff);}
            uint32_t n=0;NEC(xbox_ModernClipTriangle(&d,vi,o,&n)&&n>=3);
            bool poisoned=false;for(unsigned k=0;k<n;++k)poisoned|=!xbox_Finite32(o[k].tu);
            // Downward and toward-zero rounding may saturate addition/subtraction
            // instead of producing infinity; compare the actual emitted value.
            if(poisoned){++xbox_issued_numeric[6];NEC(!rs_issued_clip_reference(o,n));}
            NEC(same(o,n,mx));
            // Signed zero and subnormals emitted unchanged by screen projection.
            d.clipSpace=0;
            for(unsigned k=0;k<3;++k){vi[k].tl.tu=0;u32f(&vi[k].tl.sz,k?1:0x80000000u);}
            n=0;NEC(xbox_ModernClipTriangle(&d,vi,o,&n)&&n==3);NEC(same(o,n,mx));
            ++xbox_issued_numeric[7];
            // A finite world W need not produce a positive W reciprocal:
            // toward-zero/downward can saturate 640*FLT_MAX and 480*FLT_MAX
            // to finite plane values, while FTZ flushes its reciprocal to +0.
            reset(mx);d=(ModernDraw){0};d.clipSpace=1;d.pixel[0]=d.pixel[2]=1;
            for(unsigned k=0;k<3;++k){vi[k].row=-1;vi[k].tl=(D3DTLVERTEX){1,1,0,1,0xffffffff,0,0,0};
                u32f(&vi[k].tl.rhw,0x7f7fffffu);}
            n=0;if(xbox_ModernClipTriangle(&d,vi,o,&n)&&n){
                NEC(n==3&&same(o,n,mx));uint32_t bits;memcpy(&bits,&o[0].rhw,4);
                if(!bits){++xbox_issued_numeric[9];NEC(!rs_issued_clip_reference(o,n));}
            }
        }
        // Stronger check for the ordinary domain: with *every* exception
        // unmasked, a valid packet and a signaling-NaN UV rejection are both
        // nontrapping under the target's bitwise classifier. Potentially
        // trapping denormal operands are not run unguarded in a game image:
        // the production exceptional path calls the identical strict routine.
        for(unsigned k=0;k<3;++k)a[k]=(D3DTLVERTEX){48,36,0.5f,1.0f,0,0,0,0};
        const uint16_t masked=cwread();
        for(unsigned poison=0;poison<2;++poison){
            if(poison)u32f(&a[2].tu,0x7f800001u);
            reset(cfg);cwwrite((uint16_t)(masked&~63u));
            bool u=same(a,3,cfg&~0x1f80u);
            reset(cfg);cwwrite(masked);NEC(u);++xbox_issued_numeric[8];
        }
        ++xbox_issued_numeric[5];
    }
    NEC(xbox_issued_numeric[9]&&xbox_issued_numeric[8]==2*xbox_issued_numeric[5]);
    NEC(xbox_issued_numeric[1]>4000&&xbox_issued_numeric[2]&&xbox_issued_numeric[3]&&
        xbox_issued_numeric[5]>=8&&xbox_issued_numeric[6]&&xbox_issued_numeric[7]>=16);
done:
    reset(original_mx);cwwrite(original_cw);xbox_issued_numeric[10]=fault;
    xbox_issued_numeric[11]=fault?0x4641494c:0x50415353;return fault;
}
