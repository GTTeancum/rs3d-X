// Independently compiled original and inline-copy versions of the actual
// six-plane clipper; the existing synthetic corpus is reused without edits.
#define main projected_copy_shared_unused_main
#include "../deferred_clip_color_oracle.c"
#undef main

volatile uint32_t xbox_projected_copy_receipt[16];
static unsigned ref96, opt96;
void *copyCanonical(void *dst,const void *src,size_t n)
{ if(n==96)++ref96; return memcpy(dst,src,n); }
void *copyDeferred(void *dst,const void *src,size_t n)
{ if(n==96)++opt96; return memcpy(dst,src,n); }

// The original API is not restrict-qualified. Finish reading every input
// before a successful CPU commit. The private projected array cannot alias
// either caller range. The count store remains last, even inside output.
typedef union Mixed {
    ModernVert input[3];
    D3DTLVERTEX output[XBOX_MODERN_CLIPPED_MAX+2];
} Mixed;
typedef struct Overlap {uint32_t pre[4];Mixed m;uint32_t post[4];} Overlap;
static int overlap(unsigned variant,unsigned off,unsigned inside_count,uint32_t mx)
{
    Overlap a,b,before;ModernDraw d={0};d.clipSpace=1;d.pixel[0]=d.pixel[2]=1.0f;
    memset(&a,0xac,sizeof a);
    for(unsigned j=0;j<3;++j){
        ModernVert v={0};v.row=-1;v.tl.sx=(float)(j+8);
        v.tl.sy=(float)(j+12);v.tl.sz=0.5f;v.tl.rhw=1;
        v.tl.color=0x01020304u+j;v.tl.specular=0xffaabbcc;
        v.tl.tu=(float)(j+2);v.tl.tv=(float)(j+3);
        // The zero vector is on all six planes. It reaches the wholly-in
        // loop, but project_position must refuse its nonpositive W.
        if(variant==j+1){v.tl.sx=v.tl.sy=v.tl.sz=v.tl.rhw=0;}
        a.m.input[j]=v;
    }
    memcpy(&b,&a,sizeof b);memcpy(&before,&a,sizeof before);
    uint32_t na=0xface4c21u,nb=na;
    D3DTLVERTEX *oa=&a.m.output[off],*ob=&b.m.output[off];
    uint32_t *pa=inside_count?&oa[1].color:&na,*pb=inside_count?&ob[1].color:&nb;
    unsigned oldref=ref96,oldopt=opt96;
    reset_status(mx);
    bool ra=clipCanonical(&d,a.m.input,oa,pa);uint32_t sa=status();
    XboxClipPathCounts ca=countsCanonical();
    reset_status(mx);
    bool rb=clipDeferred(&d,b.m.input,ob,pb);uint32_t sb=status();
    XboxClipPathCounts cb=countsDeferred();
    if(ra!=rb||ra!=(variant==0)||na!=nb||*pa!=*pb||sa!=sb||
       memcmp(&a,&b,sizeof a)||memcmp(&ca,&cb,sizeof ca))return 21;
    if(memcmp(a.pre,before.pre,sizeof a.pre)||memcmp(a.post,before.post,sizeof a.post))return 22;
    if(ra){
        if(ca.inside!=1||*pa!=3||ref96!=oldref+1||opt96!=oldopt)return 23;
        if(!inside_count&&(oa[0].color!=0x01020304u||oa[1].color!=0x01020305u||
                           oa[2].color!=0x01020306u))return 24;
        // Callee only owns first 96 bytes, even when full buffers overlap.
        if(memcmp((unsigned char*)oa+96,(unsigned char*)&before.m.output[off]+96,
                  sizeof a.m.output-off*sizeof *oa-96))return 25;
        ++xbox_projected_copy_receipt[3];
    }else{
        if(memcmp(&before,&a,sizeof a)||ca.inside||ca.screen||ca.fallback||
           ref96!=oldref||opt96!=oldopt||na!=0xface4c21u)return 26;
        ++xbox_projected_copy_receipt[4];
    }
    ++xbox_projected_copy_receipt[2];return 0;
}
int main(void)
{
    const uint32_t saved_mx=rdmx();const uint16_t saved_cw=rdcw();unsigned err=0,where=0;
    xbox_projected_copy_receipt[0]=0x50524a43;
    for(unsigned mode=0;mode<8&&!err;++mode){
        const uint32_t mx=((saved_mx|0x1f80u)&~0xe03fu)|((mode&3u)<<13)|((mode>>2)<<15);
        wrcw((uint16_t)(((saved_cw|63u)&~0xc00u)|((mode&3u)<<10)));
        reset_status(mx);
        for(unsigned i=0;i<2048&&!err;++i){where=mode*2048+i+1;err=check(i,mx);}
        for(unsigned v=0;v<4&&!err;++v)for(unsigned off=0;off<3&&!err;++off)
            for(unsigned alias=0;alias<2&&!err;++alias){
                where=0x10000u+mode*24+v*6+off*2+alias;err=overlap(v,off,alias,mx);
            }
        if(!err)xbox_projected_copy_receipt[12]|=1u<<mode;
    }
    __asm__ volatile("fnclex":::"memory");wrcw(saved_cw);wrmx(saved_mx);
    xbox_projected_copy_receipt[1]=xbox_clip_color_receipt[1];
    xbox_projected_copy_receipt[5]=ref96;xbox_projected_copy_receipt[6]=opt96;
    xbox_projected_copy_receipt[7]=xbox_clip_color_receipt[3]+xbox_projected_copy_receipt[3];
    xbox_projected_copy_receipt[8]=xbox_clip_color_receipt[4];xbox_projected_copy_receipt[9]=xbox_clip_color_receipt[5];
    xbox_projected_copy_receipt[10]=xbox_clip_color_receipt[2];xbox_projected_copy_receipt[11]=xbox_clip_color_receipt[6];
    xbox_projected_copy_receipt[13]=xbox_clip_color_receipt[11]|(xbox_clip_color_receipt[12]<<8);
    if(!err&&(!ref96||ref96!=xbox_projected_copy_receipt[7]||opt96||
       xbox_projected_copy_receipt[1]!=16384||xbox_projected_copy_receipt[2]!=192||
       xbox_projected_copy_receipt[3]!=48||xbox_projected_copy_receipt[4]!=144||
       xbox_projected_copy_receipt[12]!=255||xbox_projected_copy_receipt[13]!=0x3f3f))err=30;
    xbox_projected_copy_receipt[14]=err?(where<<8)|err:0;
    xbox_projected_copy_receipt[15]=err?0x4641494c:0x50415353;
#ifdef RS3D_CLIP_COLOR_HOST
    for(unsigned i=0;i<16;++i)printf("%u%c",xbox_projected_copy_receipt[i],i==15?'\n':' ');
#else
    for(;;)Sleep(1000);
#endif
    return err?1:0;
}
