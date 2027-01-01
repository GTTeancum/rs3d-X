"""Instrument *only* the isolated fixture. Both paths select the original cached state normally."""
from pathlib import Path
import re,sys
src,out=map(Path,sys.argv[1:]);z=src.read_text()
m=list(re.finditer(r'(?ms)^static void set_state\(const XboxNvState \*s\)\n\{\n.*?^\}',z));assert len(m)==1
body=m[0].group(0)
assert body.count("pb_end(p);")==2 and body.count("pb_begin()")==1
# Leave every original pb_push1 and original pb_end intact. Inspect immediately
# after the pinned encoder populated the buffer, before either pb_end consumes it.
trace=body.replace('uint32_t *p = pb_begin();','uint32_t *p = pb_begin();uint32_t *const origin=p;')
trace=trace.replace('pb_end(p);','scissorPacket(origin,p);pb_end(p);')
# Capture reference and candidate as separately compiled production bodies.
# The retained old branch is selected only before a new target; never switch
# immediately after a draw where the two hardware states might not agree.
defs='''
extern unsigned scissorVariant;
extern void scissorPacket(const uint32_t*,const uint32_t*);
#undef RS3D_NV2A_REUSE_RASTER_SCISSOR
'''+trace.replace('void set_state(', 'void fixtureReference(')+'''
#define RS3D_NV2A_REUSE_RASTER_SCISSOR 1
'''+trace.replace('void set_state(', 'void fixtureCandidate(')+'''
static void set_state(const XboxNvState *s){if(scissorVariant)fixtureCandidate(s);else fixtureReference(s);}
'''
out.write_text(z[:m[0].start()]+defs+z[m[0].end():])
