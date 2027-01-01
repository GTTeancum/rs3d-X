"""Four isolated raw/audit copies of the same real setter; no marker in timed variants."""
from pathlib import Path
import re,sys
src,out=map(Path,sys.argv[1:]);z=src.read_text();m=list(re.finditer(r'(?ms)^static void set_state\(const XboxNvState \*s\)\n\{\n.*?^\}',z));assert len(m)==1
f=m[0].group();assert f.count('pb_end(p);')==2 and f.count('pb_begin()')==1
assert f.count('RS3D_NV2A_REUSE_RASTER_SCISSOR')==1
trace=f.replace('uint32_t *p = pb_begin();','uint32_t *p = pb_begin();const uint32_t *origin=p;').replace('pb_end(p);','fixtureAudit(origin,p);pb_end(p);')
new='extern void fixtureAudit(const uint32_t*,const uint32_t*);\n'
for label,macro,body in [('RawReference',0,f),('RawCandidate',1,f),('AuditReference',0,trace),('AuditCandidate',1,trace)]:
 new+='\n#undef RS3D_NV2A_REUSE_RASTER_SCISSOR\n'+('#define RS3D_NV2A_REUSE_RASTER_SCISSOR 1\n' if macro else '')+body.replace('static void set_state(',f'static __attribute__((noinline)) void fixture{label}(')+'\n'
new+='''typedef void(*FixtureSetter)(const XboxNvState*);
static FixtureSetter fixtureSetter=fixtureRawReference;
void fixtureSelect(unsigned candidate,unsigned audit){
 fixtureSetter=audit?(candidate?fixtureAuditCandidate:fixtureAuditReference):(candidate?fixtureRawCandidate:fixtureRawReference);
}
static void set_state(const XboxNvState *s){fixtureSetter(s);}
'''
out.write_text(z[:m[0].start()]+new+z[m[0].end():])
