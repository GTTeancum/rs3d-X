"""Construct a test-only binary from the user's existing port source; no title assets or dumps."""
from pathlib import Path
import sys
root,stage,out=map(Path,sys.argv[1:])
old=root/'src/dx_glue/d3d_exec.c'; modern=stage/'src/bgfx_glue/modern_exec.c'; native=stage/'src/xbox/nv2a_draw.c'
def cut(p,a,b):
 s=p.read_text(); assert s.count(a)==1,(p,a,s.count(a)); x=s.index(a); return s[x:s.index(b,x)].strip()+'\n'
parts=[cut(modern,'static u8 s_original_dither;','#endif'),cut(modern,'static struct {\n    u8  fixedDepth, linear, fogOn, lighting;','// What this frame draws.'),cut(modern,'static void MakeKey(ModernDraw* out)','// ---- lighting on the GPU ----'),cut(old,'static void ExecRenderMode(','// DLOP_BEGIN_VIEW'),cut(modern,'static void SetRenderMode(','static void SetMaterial(')]
(out/'command-slice.inc').write_text('\n'.join(parts))
s=native.read_text(); needle='p=pb_push1(p,NV097_SET_DITHER_ENABLE,s->original_dither?1u:0u);'
assert s.count(needle)==1
# Observe words already encoded by real nxdk pb_push1; do not replace the encoder, value or submission.
s=s.replace(needle,needle+'\n    {extern void observe_encoded_dither(const uint32_t*);observe_encoded_dither(p-2);}')
(out/'nv2a_draw.c').write_text(s)
