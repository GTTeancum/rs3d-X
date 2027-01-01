from pathlib import Path
import os,re,subprocess,tempfile
f=Path(__file__).resolve().parent;s=f.parents[2];base=Path(os.getenv('RS3D_TEST_BASE_TREE',s));dev=(s/'src/xbox/nv2a_draw.c').read_text()
types=re.search(r'(?ms)^typedef struct NativeVertex \{.*?^\} NativeVertex;',dev).group()
start=dev.index('    for (uint32_t i = 0; i < count; ++i) {\n        NativeVertex *o = &upload[i];');end=dev.index('    __asm__ volatile("sfence"',start);pack=dev[start:end]
th=re.search(r'(?ms)^typedef struct XboxNvTexture \{.*?^\} XboxNvTexture;', (base/'src/xbox/nv2a_draw.h').read_text()).group()
decl='#include <stdint.h>\n#include <stdbool.h>\n#include <stdio.h>\n#include <string.h>\n#include <stddef.h>\n#include <assert.h>\n#define RS3D_NV2A_PACKED_VERTEX 1\n'+th+'\ntypedef struct {float sx,sy,sz,rhw;uint32_t color,specular;float tu,tv;} D3DTLVERTEX;\n'
out=decl+types.replace('NativeVertex','ReferenceNativeVertex')+'\nstatic __attribute__((noinline)) void rawRef(const D3DTLVERTEX *v,unsigned count,const XboxNvTexture *t,ReferenceNativeVertex *upload){'+pack.replace('NativeVertex','ReferenceNativeVertex')+'}\n'
out+='#define RS3D_NV2A_COMPACT_NATIVE_UV 1\n'+types+'\nstatic __attribute__((noinline)) void rawOpt(const D3DTLVERTEX *v,unsigned count,const XboxNvTexture *t,NativeVertex *upload){'+pack+'}\n#include "cpu-inl.h"\n'
out+='int main(void){uint32_t m=0,v=0,e=0;assert(sizeof(NativeVertex)==32&&sizeof(ReferenceNativeVertex)==40&&fixtureCpuMath(&m,&v,&e));assert((m==16||m==8)&&v==m*4*59&&(e&8)&&(e&32));printf("PASS raw actual pack: %u FTZ/DAZ and rounding modes, %u vertices, all eight dword payloads and MXCSR/x87 exception flags exactly matched.\\n",m,v);}\n'
with tempfile.TemporaryDirectory() as t:
 d=Path(t);(d/'test.c').write_text(out)
 subprocess.run([os.getenv('CC','clang'),'-std=gnu17','-O2','-fwrapv','-fno-strict-aliasing','-Wall','-Wextra','-Werror','-I'+str(f),str(d/'test.c'),'-o',str(d/'test')],check=True);subprocess.run([str(d/'test')],check=True)
