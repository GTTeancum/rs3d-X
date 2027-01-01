// Isolated additional raw-pack qualification. Each MXCSR control is restored.
// Inputs beyond the public acceptance contract are raw model stress only.
static uint32_t getmx(void){uint32_t r;__asm__ volatile("stmxcsr %0":"=m"(r)::"memory");return r;}
static void setmx(uint32_t r){__asm__ volatile("ldmxcsr %0"::"m"(r):"memory");}
static void bits32(float *p,uint32_t v){memcpy(p,&v,4);}
bool fixtureCpuMath(uint32_t *modes,uint32_t *values,uint32_t *flags){
 static const uint32_t rows[]={0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x3f800000,0xbf800000,0x3f99999a,0x7f7fffff,0xff7fffff,0x3eaaaaab,0x3f000000,0x3e800001};
 static const unsigned counts[]={1,2,3,17,36};static D3DTLVERTEX in[36];static ReferenceNativeVertex ref[36];static NativeVertex opt[36];
 static void (*volatile old)(const D3DTLVERTEX*,unsigned,const XboxNvTexture*,ReferenceNativeVertex*)=rawRef;
 static void (*volatile newp)(const D3DTLVERTEX*,unsigned,const XboxNvTexture*,NativeVertex*)=rawOpt;
 struct __attribute__((aligned(16))){unsigned char data[512];} fx;__asm__ volatile("fxsave %0":"=m"(fx)::"memory");
 uint32_t mask;memcpy(&mask,fx.data+28,4);if(!mask)mask=0xffbfu;
 struct {unsigned char bytes[32];} xenv;__asm__ volatile("fnstenv %0; fldenv %0":"=m"(xenv)::"memory");uint16_t xcw;__asm__ volatile("fnstcw %0":"=m"(xcw));
 const uint32_t saved=getmx();unsigned mc=0,vc=0,ex=0;bool ok=true;
 for(unsigned j=0;j<36;++j){bits32(&in[j].sx,rows[j%16]);bits32(&in[j].sy,rows[(j+3)%16]);
  bits32(&in[j].sz,rows[(j+2)%16]);bits32(&in[j].rhw,rows[(j+7)%16]);bits32(&in[j].tu,rows[(j+13)%16]);bits32(&in[j].tv,rows[(j+5)%16]);
  in[j].color=0xff324159^(0x1234567u*j);in[j].specular=0x81234567u*j;}
 for(unsigned mode=0;mode<16;++mode){
  if((mode&1)&&!(mask&0x40u))continue;if((mode&2)&&!(mask&0x8000u))continue;
  ++mc;uint32_t csr=(saved&~(0x3fu|0x40u|0x6000u|0x8000u))|0x1f80u|((mode>>2)<<13)|((mode&1)?0x40u:0)|((mode&2)?0x8000u:0);
  uint16_t cw=(uint16_t)((xcw|0x3fu)&~0x0c00u)|((mode>>2)<<10);
  for(unsigned tex=0;tex<4;++tex){XboxNvTexture d={NULL,tex==2?7:1023,tex==2?5:767,4096,tex==1};const XboxNvTexture *t=tex?&d:NULL;
   for(unsigned q=0;q<sizeof counts/sizeof counts[0];++q){unsigned n=counts[q];
    uint16_t xa,xb;__asm__ volatile("fnclex; fldcw %0"::"m"(cw):"memory");setmx(csr);old(in,n,t,ref);uint32_t a=getmx();__asm__ volatile("fnstsw %0":"=am"(xa)::"memory");
    __asm__ volatile("fnclex; fldcw %0"::"m"(cw):"memory");setmx(csr);newp(in,n,t,opt);uint32_t b=getmx();__asm__ volatile("fnstsw %0":"=am"(xb)::"memory");
    if(a!=b||((xa^xb)&0x7fu))ok=false;ex|=(a|xa)&63u;
    for(unsigned j=0;j<n;++j){if(memcmp(&ref[j],&opt[j],28)||memcmp(&ref[j].fog,&opt[j].fog,4))ok=false;++vc;}
   }
  }
 }
 __asm__ volatile("fnclex; fldenv %0"::"m"(xenv):"memory");setmx(saved);*modes=mc;*values=vc;*flags=ex;return ok;
}
