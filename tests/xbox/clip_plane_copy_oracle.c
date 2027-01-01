// Reuse the complete six-plane direct oracle. Here "Deferred" means deferring
// unchanged polygon copies; both linked clippers use the same color setting.
#define main old_clip_oracle_unused_entry
#include "deferred_clip_color_oracle.c"
#undef main

typedef struct PlaneEvent {unsigned p,n,kept,writes,cuts;} PlaneEvent;
static PlaneEvent plane_a[6],plane_b[6];static unsigned ea,eb;
static uint32_t ncases,nplanes,unchanged,originalcopies,nextcopies,cutcount,keepmask,changemask,badlater,modebits;
static uint32_t first_unmoved,interior_unmoved,prefix_changed;
volatile uint32_t xbox_plane_copy_receipt[20];
void rs3d_PlaneRef(unsigned p,unsigned n,unsigned k,unsigned w,unsigned c){if(ea<6)plane_a[ea]=(PlaneEvent){p,n,k,w,c};++ea;}
void rs3d_PlaneNew(unsigned p,unsigned n,unsigned k,unsigned w,unsigned c){if(eb<6)plane_b[eb]=(PlaneEvent){p,n,k,w,c};++eb;}
static unsigned events(void){
 if(ea!=eb||ea>6)return 21;unsigned prior_static=0,prior_changed=0;
 for(unsigned z=0;z<ea;++z){
    PlaneEvent a=plane_a[z],b=plane_b[z];bool same=a.n==a.kept&&!a.cuts;
    if(a.p!=b.p||a.n!=b.n||a.kept!=b.kept||a.cuts!=b.cuts||a.n>12||a.p>=6)return 22;
    if(a.writes!=a.kept||b.writes!=(same?0u:a.kept))return 23;
    originalcopies+=a.writes;nextcopies+=b.writes;cutcount+=a.cuts;++nplanes;
    if(same){++unchanged;keepmask|=1u<<a.p;if(!prior_changed)++first_unmoved;else ++interior_unmoved;++prior_static;}
    else{changemask|=1u<<a.p;if(prior_static)++prefix_changed;++prior_changed;}
 }
 ea=eb=0;++ncases;return 0;
}
static unsigned extreme(unsigned i,uint32_t mx){
 ModernDraw d;ModernVert v[3];make_case(18,&d,v);
 d.pixel[0]=d.pixel[2]=1;d.pixel[1]=d.pixel[3]=0;d.depth[0]=0;
 for(unsigned j=0;j<3;++j){v[j].tl.sx=(float)(64+80*j);v[j].tl.sy=(float)(96+j*52);
   v[j].tl.sz=(float)(j+1)*0.1875f;v[j].tl.rhw=1;v[j].row=-1;v[j].tl.color=random_u();v[j].tl.specular=random_u();}
 const unsigned rot=(i/32)%3,k=i&31u,r2=(rot+1)%3,r3=(rot+2)%3;
 switch(k){
 case 0:putbits(&v[rot].tl.sx,0x80000000);v[r2].tl.sx=-15;break;
 case 1:putbits(&v[rot].tl.sy,0x80000000);v[r2].tl.sy=-57;break;
 case 2:putbits(&v[rot].tl.sz,0x80000000);v[r2].tl.sz=-.75f;break;
 case 3:v[rot].tl.sx=640;v[r2].tl.sx=768;break;
 case 4:v[rot].tl.sy=480;v[r2].tl.sy=640;break;
 case 5:v[rot].tl.sz=1;v[r2].tl.sz=2;break;
 case 6:v[rot].tl.sx=-1;v[r2].tl.sy=768;v[r3].tl.sz=-.125f;break;
 case 7:v[rot].tl.sx=1536;v[r2].tl.sy=-256;v[r3].tl.sz=1.25f;break;
 case 8:putbits(&v[rot].tl.sx,0x7f7fffff);putbits(&v[r2].tl.sx,0xff7fffff);v[r3].tl.sy=-1;break;
 case 9:putbits(&v[rot].tl.rhw,0x7f7fffff);v[r2].tl.sz=-.125f;break;
 case 10:putbits(&v[rot].tl.rhw,1);v[r2].tl.sz=-.125f;break;
 case 11:putbits(&v[rot].tl.rhw,0x80000001);v[r2].tl.sy=-.25f;break;
 case 12:putbits(&v[rot].tl.sz,0x7f7fffff);putbits(&v[r2].tl.sz,0xff7fffff);break;
 case 13:putbits(&v[rot].tl.sy,0x7f7fffff);putbits(&v[r2].tl.sy,0xff7fffff);break;
 case 14:v[rot].tl.rhw=0;v[r2].tl.sz=-2;break;
 case 15:v[rot].tl.rhw=-1;v[r3].tl.sy=800;break;
 case 16:putbits(&d.pixel[0],0x7f7fffff);v[rot].tl.sx=1;v[r2].tl.sx=-1;v[r3].tl.sx=0;break;
 case 17:putbits(&d.pixel[2],0x7f7fffff);v[rot].tl.sy=1;v[r2].tl.sy=-1;v[r3].tl.sy=0;break;
 case 18:putbits(&d.fogZ[1],0x7f7fffff);d.fog=1;v[r3].tl.sz=-.25f;break;
 case 19:v[rot].tl.sz=0;v[r2].tl.sz=0;v[r3].tl.sz=-1;break;
 case 20:v[rot].tl.sx=640;v[r2].tl.sx=640;v[r3].tl.sx=641;break;
 case 21:v[rot].tl.sy=0;v[r2].tl.sy=0;v[r3].tl.sy=-1;break;
 case 22:putbits(&v[rot].tl.sx,0x7f800001);break;
 case 23:putbits(&d.depth[1],0xffc12345);break;
 case 24:v[rot].tl.sx=-.25f;v[r2].tl.tu=0;putbits(&v[r3].tl.tv,0x7f7fffff);putbits(&v[r2].tl.tv,0xff7fffff);break;
 case 25:d.fog=1;putbits(&d.fogZ[3],0x7f800001);break;
 case 26:putbits(&d.pixel[1],0x80000001);v[r2].tl.sx=-.25f;break;
 case 27:v[rot].tl.sx=0;v[rot].tl.sy=0;v[r2].tl.sx=-10;v[r2].tl.sy=-10;break;
 case 28:v[rot].tl.sy=480;v[rot].tl.sz=1;v[r2].tl.sy=481;v[r2].tl.sz=1.001f;break;
 case 29:d.pixel[0]=-1;v[rot].tl.sx=-12;v[r3].tl.sz=-.25f;break;
 case 30:putbits(&v[rot].tl.rhw,0x7a800000);v[r2].tl.sy=-2;break;
 default:v[rot].tl.sz=0;putbits(&v[r2].tl.sz,0x80000000);v[r3].tl.sx=-1;break;
 }
 if(i&128){ModernVert tmp=v[r2];v[r2]=v[r3];v[r3]=tmp;}
 Guarded a,b;uint32_t na=0xa4338771,nb=na;memset(&a,0xc5,sizeof a);memset(&b,0xc5,sizeof b);
 reset_status(mx);bool aa=clipCanonical(&d,v,a.v,&na);unsigned fa=status();XboxClipPathCounts ca=countsCanonical();
 reset_status(mx);bool bb=clipDeferred(&d,v,b.v,&nb);unsigned fb=status();XboxClipPathCounts cb=countsDeferred();
 if(aa!=bb||na!=nb||memcmp(&a,&b,sizeof a)||memcmp(&ca,&cb,sizeof ca)||fa!=fb)return 30;
 for(unsigned j=0;j<4;++j)if(a.before[j]!=0xc5c5c5c5||a.after[j]!=0xc5c5c5c5)return 31;
 if(!aa&&ea)++badlater;return events();
}
int main(void){
 uint32_t saved=rdmx();uint16_t cw=rdcw();unsigned err=0;volatile uint32_t *r=xbox_plane_copy_receipt;r[0]=0x504c4e45;
 for(unsigned mode=0;mode<8&&!err;mode++){
    const uint32_t mx=((saved|0x1f80u)&~0xe03fu)|((mode&3u)<<13)|((mode>>2)<<15);
    wrcw((uint16_t)(((cw|63u)&~0xc00u)|((mode&3u)<<10)));reset_status(mx);
    for(unsigned i=0;i<2048&&!err;i++){
       err=(unsigned)check(i,mx);if(!err)err=events();
       if(err)r[14]=((mode*2048u+i+1u)<<8)|err;
    }
    for(unsigned i=0;i<256&&!err;i++){err=extreme(i,mx);if(err)r[14]=((mode*256u+i+16385u)<<8)|err;}
    if(!err)modebits|=1u<<mode;
 }
 __asm__ volatile("fnclex":::"memory");wrcw(cw);wrmx(saved);
 if(!err&&!(ncases==18432&&unchanged>0&&nplanes>unchanged&&originalcopies>nextcopies&&keepmask==63&&changemask==63&&
            modebits==255&&badlater>0&&first_unmoved&&interior_unmoved&&prefix_changed)){err=32;r[14]=err;}
 r[1]=ncases;r[2]=nplanes;r[3]=unchanged;r[4]=originalcopies;r[5]=nextcopies;r[6]=originalcopies-nextcopies;
 r[7]=cutcount;r[8]=keepmask;r[9]=changemask;r[10]=badlater;r[11]=modebits;
 r[12]=interior_unmoved;r[13]=prefix_changed;r[15]=err?0x4641494c:0x50415353;
#if defined(RS3D_CLIP_COLOR_HOST)
 printf("%s",err?"FAIL":"PASS");for(unsigned i=0;i<16;++i)printf(" %u",r[i]);puts("");
#else
 for(;;)Sleep(1000);
#endif
 return err?1:0;
}
