// Raw class probe and direct, same-image, complete world-clipping differential.
// Reuse the ordered synthetic geometry/guards/sticky-status oracle. The only
// production difference is the positive-normal arm inside the existing tests.
#define main unused_direct_color_oracle_entry
#include "deferred_clip_color_oracle.c"
#undef main

extern bool clipPlainRef(const ModernDraw*,const ModernVert[3],D3DTLVERTEX[XBOX_MODERN_CLIPPED_MAX],uint32_t*);
extern bool clipPlainNew(const ModernDraw*,const ModernVert[3],D3DTLVERTEX[XBOX_MODERN_CLIPPED_MAX],uint32_t*);
extern bool rs3d_NormalRef(const uint32_t*);
extern bool rs3d_NormalNew(const uint32_t*);
static uint32_t note_ref[2],note_new[2];
static uint32_t order_ref[18],order_new[18];static unsigned no_ref,no_new;
void rs3d_NormalRefNote(unsigned fast,uint32_t raw)
{if(fast<2)++note_ref[fast];if(no_ref<18)order_ref[no_ref]=raw;++no_ref;}
void rs3d_NormalNewNote(unsigned fast,uint32_t raw)
{if(fast<2)++note_new[fast];if(no_new<18)order_new[no_new]=raw;++no_new;}
volatile uint32_t xbox_clip_normal_range_receipt[25];
static uint32_t plain_cases,directed_cases,directed_unmasked;
static uint32_t overflow_controls,cross_cases;static bool cross_trace;
static unsigned plain_one(ModernDraw *d,ModernVert v[3],uint32_t mx,unsigned null_kind,bool empty)
{
    Guarded a,b;ModernDraw ds;ModernVert vs[3];memcpy(&ds,d,sizeof ds);memcpy(vs,v,sizeof vs);
    memset(&a,0xcd,sizeof a);memset(&b,0xcd,sizeof b);uint32_t na=0x123facdeu,nb=na;
    reset_status(mx);bool ra=clipPlainRef(null_kind==46?NULL:d,null_kind==47?NULL:v,null_kind==48?NULL:a.v,null_kind==49?NULL:&na);
    uint32_t sa=status();if(memcmp(vs,v,sizeof vs)||memcmp(&ds,d,sizeof ds))return 45;
    reset_status(mx);bool rb=clipPlainNew(null_kind==46?NULL:d,null_kind==47?NULL:v,null_kind==48?NULL:b.v,null_kind==49?NULL:&nb);
    uint32_t sb=status();
    if(sa!=sb||ra!=rb||na!=nb||memcmp(&a,&b,sizeof a)||memcmp(vs,v,sizeof vs)||memcmp(&ds,d,sizeof ds))return 41;
    if(empty&&(!ra||na||(sa&8u)||((sa>>8)&8u)))return 42;
    if(cross_trace){
        // A trace which perturbs overflow flags is not a valid control.
        // Check each instrumented body against the ORDINARY exact result.
        Guarded z;XboxClipPathCounts ca,cb;no_ref=no_new=0;
        for(unsigned lane=0;lane<2;++lane){
            memset(&z,0xcd,sizeof z);uint32_t nz=0x123facdeu;
            bool (*entry)(const ModernDraw*,const ModernVert*,D3DTLVERTEX*,uint32_t*)=lane?clipDeferred:clipCanonical;
            reset_status(mx);bool rz=entry(null_kind==46?NULL:d,null_kind==47?NULL:v,null_kind==48?NULL:z.v,null_kind==49?NULL:&nz);
            uint32_t sz=status();if(lane)cb=countsDeferred();else ca=countsCanonical();
            if(sz!=sa||rz!=ra||nz!=na||memcmp(&z,&a,sizeof a)||
               memcmp(vs,v,sizeof vs)||memcmp(&ds,d,sizeof ds))return 46+lane;
        }
        if(no_ref!=no_new||no_ref>18||memcmp(order_ref,order_new,no_ref*4u)||memcmp(&ca,&cb,sizeof ca))return 48;
        ++cross_cases;
    }else ++plain_cases;
    return 0;
}
static unsigned adversarial(unsigned k,uint32_t mx)
{
    // Positive huge but finite w. Near, far, left or top rejects every
    // input corner before later 640*w/480*w need to run. This case catches
    // a speculative side-plane multiply even when identical TL output is empty.
    ModernDraw d;ModernVert v[3];memset(&d,0,sizeof d);memset(v,0,sizeof v);
    d.clipSpace=1;d.pixel[0]=d.pixel[2]=1.0f;
    const unsigned side=k%4;float w;putbits(&w,(k&4)?0x7cffffffu:0x7c000000u);
    for(unsigned j=0;j<3;++j){
        v[j].row=-1;v[j].tl.rhw=w;v[j].tl.sz=side==0?-0.5f:side==1?1.5f:0.5f;
        // For left/top rejection require exact zero high coordinate scale
        // in earlier side test(s) when those earlier products are reachable.
        v[j].tl.sx=side==2?-1.0f:0.5f;v[j].tl.sy=side==3?-1.0f:0.5f;
        v[j].tl.color=0xff102030u+j;
    }
    // At top (plane 4), the right plane 3 *is* evaluated and itself can
    // overflow and reject before reaching top. Keep this case a plain
    // exact pair; only earlier near/far/left empties require no overflow.
    unsigned err=plain_one(&d,v,mx,0,side!=3);
    if(!err&&!cross_trace)++directed_cases;
    return err;
}

static unsigned mxcsr_mask(void)
{
    // DAZ is optional on the old SSE host. Never request a reserved bit.
    struct {unsigned char b[512];} __attribute__((aligned(16))) s;
    uint32_t mask;__asm__ volatile("fxsave %0":"=m"(s)::"memory");
    __builtin_memcpy(&mask,s.b+28,4);return mask?mask:0xffbfu;
}
static unsigned raw_kind(uint32_t u)
{
    unsigned s=u>>31,exp=(u>>23)&255,mant=u&0x7fffffu;
    if(!exp)return (mant?4u:2u)+s;
    if(exp!=255)return s;                // pos/neg normal
    if(!mant)return 6u+s;
    return (mant&0x400000u?10u:8u)+s;    // infinities, signalling/quiet NaNs
}
static unsigned raw_one(uint32_t bits,uint32_t mx)
{
    uint32_t br=note_ref[0],bt=note_new[0]+note_new[1],bf=note_new[1];
    no_ref=no_new=0;
    reset_status(mx);bool a=rs3d_NormalRef(&bits);uint32_t ma=status();
    reset_status(mx);bool b=rs3d_NormalNew(&bits);uint32_t mb=status();
    unsigned k=raw_kind(bits),fast=k==0;
    if(no_ref!=1||no_new!=1||order_ref[0]!=bits||order_new[0]!=bits)return 35;
    if(a!=b||ma!=mb||note_ref[1]||note_ref[0]!=br+1||
       note_new[0]+note_new[1]!=bt+1||note_new[1]!=bf+fast)return 31;
    // ±subnormal behavior is always compared with the literal oracle, not
    // assumed. A host which enables DAZ can interpret negative ones as zero.
    if((k<=3||k>=6)&&a!=(k==1||k>=6))return 32;
    ++xbox_clip_normal_range_receipt[8];xbox_clip_normal_range_receipt[9]+=fast;
    xbox_clip_normal_range_receipt[10]|=1u<<k;return 0;
}
int main(void)
{
    uint32_t mx_saved=rdmx(),mxmask=mxcsr_mask();uint16_t cw=rdcw();
    unsigned err=0,index=0;
    xbox_clip_normal_range_receipt[0]=0x504e524du;
    // Run the same full geometry suite on *uninstrumented* production
    // trace shapes. Preserve the random stream of the independent raw suite.
    seed=0x793c015fu;
    for(unsigned mode=0;mode<8&&!err;++mode){
        uint32_t mx=((mx_saved|0x1f80u)&~0xe03fu)|((mode&3u)<<13)|((mode>>2)<<15);
        wrcw((uint16_t)(((cw|63u)&~0xc00u)|((mode&3u)<<10)));
        // Positive control: the omitted right-plane product really raises
        // overflow on this machine for BOTH test widths in each FP mode.
        for(unsigned hi=0;hi<2&&!err;++hi){
            float width;putbits(&width,hi?0x7cffffffu:0x7c000000u);
            volatile float rw=width;reset_status(mx);
            volatile float product=640.0f*rw;(void)product;
            uint32_t flags=status();if(!(flags&8u)&&!((flags>>8)&8u))err=44;
            else ++overflow_controls;
        }
        for(unsigned k=0;k<8&&!err;++k){index=mode*8+k;err=adversarial(k,mx);}
        for(unsigned i=0;i<2048&&!err;++i){
            ModernDraw d;ModernVert v[3];make_case(i,&d,v);index=mode*2048+i;
            err=plain_one(&d,v,mx,i%64,false);
        }
        // x86 ROUND_DOWN can signal inexact, so unmask ONLY overflow
        // and exercise the near/far/left all-rejected cases separately.
        for(unsigned k=0;k<7&&!err;++k)if(k%4!=3){
            uint32_t no_ov=mx&~0x400u;
            reset_status(no_ov);wrcw((uint16_t)((((cw|63u)&~0xc00u)|((mode&3u)<<10))&~8u));index=mode*8+k;
            err=adversarial(k,no_ov);if(!err&&!cross_trace)++directed_unmasked;
            __asm__ volatile("fnclex":::"memory");wrcw((uint16_t)(cw|63u));wrmx(mx);
        }
    }
    // Now verify traced behavior against both real production binaries.
    cross_trace=true;seed=0x793c015fu;
    for(unsigned mode=0;mode<8&&!err;++mode){
        uint32_t mx=((mx_saved|0x1f80u)&~0xe03fu)|((mode&3u)<<13)|((mode>>2)<<15);
        wrcw((uint16_t)(((cw|63u)&~0xc00u)|((mode&3u)<<10)));
        for(unsigned i=0;i<2048&&!err;++i){
            uint32_t sr=seed,ar=note_ref[0],an=note_new[1],bn=note_new[0];
            index=mode*2048+i;no_ref=no_new=0;err=(unsigned)check(i,mx);
            if(!err&&(no_ref!=no_new||no_ref>18||memcmp(order_ref,order_new,no_ref*4u)))err=36;
            xbox_clip_normal_range_receipt[2]+=note_ref[0]-ar;
            xbox_clip_normal_range_receipt[3]+=note_new[1]-an;
            xbox_clip_normal_range_receipt[4]+=note_new[0]-bn;
            if(!err){ModernDraw d;ModernVert v[3];seed=sr;make_case(i,&d,v);
                err=plain_one(&d,v,mx,i%64,false);}

        }
        for(unsigned k=0;k<8&&!err;++k){index=mode*8+k;err=adversarial(k,mx);}
        for(unsigned k=0;k<7&&!err;++k)if(k%4!=3){
            uint32_t no_ov=mx&~0x400u;
            reset_status(no_ov);wrcw((uint16_t)((((cw|63u)&~0xc00u)|((mode&3u)<<10))&~8u));
            index=mode*8+k;err=adversarial(k,no_ov);
            __asm__ volatile("fnclex":::"memory");wrcw((uint16_t)(cw|63u));wrmx(mx);
        }
        if(!err)xbox_clip_normal_range_receipt[14]|=1u<<mode;
    }
    xbox_clip_normal_range_receipt[1]=xbox_clip_color_receipt[1];
    xbox_clip_normal_range_receipt[5]=xbox_clip_color_receipt[3];
    xbox_clip_normal_range_receipt[6]=xbox_clip_color_receipt[4];
    xbox_clip_normal_range_receipt[7]=xbox_clip_color_receipt[7];
    xbox_clip_normal_range_receipt[12]=xbox_clip_color_receipt[11];
    xbox_clip_normal_range_receipt[13]=xbox_clip_color_receipt[12];
    if(!err&&(note_ref[1]||note_ref[0]!=note_new[0]+note_new[1]||
             !note_new[0]||!note_new[1]||xbox_clip_color_receipt[11]!=63||
             xbox_clip_color_receipt[12]!=63))err=30;
    static const uint32_t m[]={0,1,2,0x7f,0x7fff,0x3fffff,0x400000,0x400001,0x7ffffe,0x7fffff};
    const unsigned modes=mxmask&0x40u?16u:8u;
    for(unsigned mode=0;mode<modes&&!err;++mode){
        // Four rounding modes; FTZ off/on; and only if supported, DAZ off/on.
        uint32_t mx=((mx_saved|0x1f80u)&~0xe07fu)|((mode&3u)<<13)|(((mode>>2)&1u)<<15)|((mode>>3)<<6);
        wrcw((uint16_t)(((cw|63u)&~0xc00u)|((mode&3u)<<10)));
        for(unsigned c=0;c<512&&!err;++c)for(unsigned j=0;j<10&&!err;++j){
            index=mode*7168+c*10+j;err=raw_one((c<<23)|m[j],mx);
        }
        for(unsigned j=0;j<2048&&!err;++j){index=mode*7168+5120+j;err=raw_one(random_u(),mx);}
        if(!err)xbox_clip_normal_range_receipt[11]|=1u<<mode;
    }
    // Positive normals cannot raise a comparison exception in either route.
    // Exercise actual exception-unmasked control only on those normal words.
    if(!err){
        uint32_t mx=mx_saved&~0x1fbfu;
        reset_status(mx);wrcw((uint16_t)(cw&~63u));
        for(unsigned e=1;e<255&&!err;++e){uint32_t u=(e<<23)|(0x1251u*e&0x7fffffu);
            bool a=rs3d_NormalRef(&u);uint32_t sa=status();bool b=rs3d_NormalNew(&u);
            if(a||b||sa||status())err=33;else ++xbox_clip_normal_range_receipt[15];
        }
    }
    __asm__ volatile("fnclex":::"memory");wrcw(cw);wrmx(mx_saved);
    if(!err&&(xbox_clip_normal_range_receipt[10]!=4095||xbox_clip_normal_range_receipt[15]!=254||
        xbox_clip_normal_range_receipt[8]!=modes*7168u||
        xbox_clip_normal_range_receipt[11]!=((1u<<modes)-1u)||
        xbox_clip_normal_range_receipt[14]!=255||xbox_clip_normal_range_receipt[1]!=16384))err=34;
    xbox_clip_normal_range_receipt[16]=modes;
    xbox_clip_normal_range_receipt[17]=err?index:0;
    xbox_clip_normal_range_receipt[18]=err;
    xbox_clip_normal_range_receipt[19]=plain_cases;
    xbox_clip_normal_range_receipt[20]=directed_cases;
    xbox_clip_normal_range_receipt[21]=directed_unmasked;
    xbox_clip_normal_range_receipt[22]=overflow_controls;
    if(!err&&(plain_cases!=16496||directed_cases!=112||directed_unmasked!=48||overflow_controls!=16||cross_cases!=16496))err=43;
    xbox_clip_normal_range_receipt[18]=err;
    xbox_clip_normal_range_receipt[23]=cross_cases;
    xbox_clip_normal_range_receipt[24]=err?0x4641494cu:0x50415353u;
#ifdef RS3D_CLIP_COLOR_HOST
    printf("%s",err?"FAIL":"PASS");for(unsigned j=0;j<25;++j)printf(" %u",xbox_clip_normal_range_receipt[j]);puts("");
#else
    for(;;)Sleep(1000);
#endif
    return err?1:0;
}
