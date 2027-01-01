"""Only the synthetic diagnostic: compile independent production upload and array encoders."""
from pathlib import Path
import sys,re
n,o=map(Path,sys.argv[1:]);z=n.read_text()
types=re.search(r'(?ms)^typedef struct NativeVertex \{.*?^\} NativeVertex;',z).group()
i=z.index('static uint32_t *attribute_packet(');j=z.index('const uint32_t *xbox_NvReadBack(',i)
draw=z[i:j]
assert draw.count('__asm__ volatile("sfence" ::: "memory");')==1
# The same reference/candidate pack run unmodified in all ordinary scene tests.
# A separate diagnostic alone can deliberately poison the REF-only extra floats.
# Observe actual packed bytes, actual pbkit-encoded format/offset, no GPU replacements.
def observe(d,ref):
 tag=str(int(ref))
 d=d.replace('__asm__ volatile("sfence" ::: "memory");',
 ('''if(fixturePoisonArray){for(unsigned i=0;i<count;++i){upload[i].tex[2]=1.0f;upload[i].tex[3]=0.0f;}}\n''' if ref else '')+
 '__asm__ volatile("sfence" ::: "memory");\n    fixturePacked('+tag+',upload,count,sizeof *upload,offsetof('+('ReferenceNativeVertex' if ref else 'NativeVertex')+',fog),vertex_used-count);')
 old='''        p = pb_push1(p, NV097_SET_VERTEX_DATA_ARRAY_FORMAT + index * 4,
            format | (size << 4) | (sizeof('''+('ReferenceNativeVertex' if ref else 'NativeVertex')+''') << 8));'''
 new='''    {
'''+old+'''
        fixtureFormat('''+tag+''',index,p[-2],p[-1]);
    }'''
 assert d.count(old)==1;d=d.replace(old,new)
 t='return pb_push1(p, NV097_SET_VERTEX_DATA_ARRAY_OFFSET + index * 4, address);'
 assert d.count(t)==1;d=d.replace(t,'p=pb_push1(p,NV097_SET_VERTEX_DATA_ARRAY_OFFSET + index*4,address);fixtureOffset('+tag+',index,p[-2],p[-1],physical('+('ref_gpu' if ref else 'vertices_gpu')+'));return p;')
 return d
h='''extern unsigned fixturePoisonArray;
extern void fixturePacked(unsigned,const void*,unsigned,unsigned,unsigned,unsigned);
extern void fixtureFormat(unsigned,unsigned,uint32_t,uint32_t);
extern void fixtureOffset(unsigned,unsigned,uint32_t,uint32_t,uint32_t);
'''
left=observe(draw,False)
r=draw.replace('NativeVertex','ReferenceNativeVertex').replace('vertices_gpu','ref_gpu').replace('vertex_dma','ref_dma').replace('attribute_packet','reference_attribute_packet').replace('static void attribute(', 'static void reference_attribute(').replace('    attribute(', '    reference_attribute(')
r=r.replace('xbox_NvDrawTL','fixtureRefDraw').replace('draw_tl(','reference_draw_tl(').replace('xbox_NvDrawIssuedClip','reference_NvDrawIssuedClip')
r=observe(r,True)
extra='''
#if !defined(RS3D_NV2A_STATE_CACHE) || !defined(RS3D_NV2A_ARENA_DMA) || defined(XBOX_ISSUED_CLIP) || defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
#error "isolated compact format fixture requires its real two-array/state/DMA lane"
#endif
#undef RS3D_NV2A_COMPACT_NATIVE_UV
#undef NV_TEX_SIZE
#define NV_TEX_SIZE 4
'''+types.replace('NativeVertex','ReferenceNativeVertex')+'''
_Static_assert(sizeof(ReferenceNativeVertex)==40 && offsetof(ReferenceNativeVertex,tex)==20 && offsetof(ReferenceNativeVertex,fog)==36,"reference format");
static ReferenceNativeVertex *ref_gpu;
static XboxVertexDmaWindow ref_dma;
'''+r+'''
#undef NV_TEX_SIZE
#define NV_TEX_SIZE 2
#define RS3D_NV2A_COMPACT_NATIVE_UV 1
bool fixtureRefOpen(void){
 if(!initialized||ref_gpu||vertex_capacity!=VERTEX_ARENA||vertex_dma.bytes!=VERTEX_ARENA*sizeof(NativeVertex))return false;
 ref_gpu=MmAllocateContiguousMemoryEx(sizeof *ref_gpu*vertex_capacity,0,NV2A_ADDRESS_LIMIT,0,PAGE_READWRITE|PAGE_WRITECOMBINE);
 return ref_gpu&&xbox_VertexDmaOpen(&ref_dma,ref_gpu,sizeof *ref_gpu*vertex_capacity,NV2A_ADDRESS_LIMIT,physical);
}
void fixtureRefClose(void){finish_gpu();MmFreeContiguousMemory(ref_gpu);ref_gpu=NULL;}
void fixtureRefetch(void){vertex_format_valid=false;}
uint32_t fixtureUsed(void){return vertex_used;}
void fixtureInspectShader(bool inspect){if(!inspect){upload_vertex_program();return;}
 static const uint32_t code[]={
#include "compact_probe.inl"
 };uint32_t *p=pb_begin();p=pb_push1(p,NV097_SET_TRANSFORM_PROGRAM_START,0);
 p=pb_push1(p,NV097_SET_TRANSFORM_EXECUTION_MODE,NV097_SET_TRANSFORM_EXECUTION_MODE_MODE_PROGRAM|(NV097_SET_TRANSFORM_EXECUTION_MODE_RANGE_MODE_PRIV<<2));
 p=pb_push1(p,NV097_SET_TRANSFORM_PROGRAM_CXT_WRITE_EN,0);p=pb_push1(p,NV097_SET_TRANSFORM_PROGRAM_LOAD,0);pb_end(p);
 for(unsigned i=0;i<sizeof code/sizeof code[0];i+=4){p=pb_begin();pb_push(p++,NV097_SET_TRANSFORM_PROGRAM,4);memcpy(p,code+i,16);p+=4;pb_end(p);}
}
'''
begin=draw.index('    for (uint32_t i = 0; i < count; ++i) {\n        NativeVertex *o = &upload[i];');end=draw.index('    __asm__ volatile("sfence"',begin);loop=draw[begin:end]
assert loop.count('o->tex[2] = 0; o->tex[3] = 1;')==1
raw='\n#undef RS3D_NV2A_COMPACT_NATIVE_UV\nstatic __attribute__((noinline)) void rawRef(const D3DTLVERTEX *v,unsigned count,const XboxNvTexture *t,ReferenceNativeVertex *upload){\n'+loop.replace('NativeVertex','ReferenceNativeVertex')+'}\n'
raw+='#define RS3D_NV2A_COMPACT_NATIVE_UV 1\nstatic __attribute__((noinline)) void rawOpt(const D3DTLVERTEX *v,unsigned count,const XboxNvTexture *t,NativeVertex *upload){\n'+loop+'}\n#include "cpu-inl.h"\n'
o.write_text(z[:i]+h+left+extra+raw+z[j:])

