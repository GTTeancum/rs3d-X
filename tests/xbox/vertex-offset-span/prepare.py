"""Qualification-only narrowing of the genuine window; the address writer and hardware remain real."""
from pathlib import Path
import sys
src,out=map(Path,sys.argv[1:]);s=src.read_text()
def sub(a,b):
 global s
 assert s.count(a)==1,(a,s.count(a));s=s.replace(a,b)
prefix='''extern unsigned fixtureVariant,fixtureMode;
extern void fixtureBad(unsigned,unsigned,uint32_t,uint32_t);
extern void fixtureTrace(const uint32_t*,const uint32_t*,const void*,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);
static XboxVertexDmaWindow fx_saved;
static unsigned fx_hit,fx_lookup;
static uint32_t fx_physical(const void *p){++fx_lookup;return physical(p);}
static void fx_choose(const NativeVertex *v){
 if(!fx_saved.bytes)fx_saved=vertex_dma;
 if(!fx_saved.bytes)fixtureBad(1,0,0,1);
 const NativeVertex *first=v;unsigned bytes=sizeof *v;
 switch(fixtureMode){
 case 0:vertex_dma=fx_saved;break;
 case 4:vertex_dma=(XboxVertexDmaWindow){0};break;
 case 1: case 2: case 3: case 5:
  if(fixtureMode==2)bytes=offsetof(NativeVertex,color)+1;
  else if(fixtureMode==3)--bytes;
  else if(fixtureMode==5)first=v==vertices_gpu+vertex_capacity-1?vertices_gpu:vertices_gpu+vertex_capacity-1;
  if(!xbox_VertexDmaOpen(&vertex_dma,first,bytes,NV2A_ADDRESS_LIMIT,physical))fixtureBad(2,0,0,1);
  break;
 default:fixtureBad(3,0,fixtureMode,5);
 }
 fx_hit=fx_lookup=0;
}
'''
sub('static uint32_t *attribute_packet(',prefix+'static uint32_t *attribute_packet(')
sub('        address=physical(data);','        address=fx_physical(data);')
sub('    *packet=p;\n    return true;','    ++fx_hit;*packet=p;\n    return true;')
sub('    NativeVertex *upload=vertices_gpu+vertex_used;','    NativeVertex *upload=vertices_gpu+vertex_used;fx_choose(upload);')
sub('    if(!emit_known_vertex_offsets(&p,upload)){','    const uint32_t *fx_start=p;\n    if(!fixtureVariant || !emit_known_vertex_offsets(&p,upload)){')
sub('''    }
#endif
#if !defined(RS3D_NV2A_DRAW_COMMIT)
    pb_end(p);''','''    }
    fixtureTrace(fx_start,p,upload,sizeof *upload,vertex_format_valid,fx_hit,fx_lookup,
                 vertex_used-count,offsetof(NativeVertex,fog),offsetof(NativeVertex,tex));
    vertex_dma=fx_saved;
#endif
#if !defined(RS3D_NV2A_DRAW_COMMIT)
    pb_end(p);''')
out.write_text(s)
