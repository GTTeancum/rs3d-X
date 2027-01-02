#!/usr/bin/env python3
"""Donor-free boundary/fault tests. Compiles the real Reserve and reporting code."""
import os,subprocess,tempfile
from pathlib import Path
h=Path(__file__).resolve().parent;r=h.parents[2];exe=r/'src/bgfx_glue/modern_exec.c';source=exe.read_text();mesh=(r/'src/hal/hal_mesh.c').read_text();a=mesh.index('u32 __fastcall hal_BuildMeshDL(');assert a<mesh.index('xbox_MeshSortCheck(',a)<mesh.index('hal_ObjectBeginDL(obj);',a)<mesh.index('hal_NextSortStamp();',a);assert mesh.index('abort();',a)<mesh.index('hal_ObjectBeginDL(obj);',a)
cut=source[source.index('// What this frame draws.'):source.index('#if defined(RS3D_TEST_TERRAIN_KEY_NATIVE)\nextern uint32_t')]
assert cut.count('static ModernVert* Reserve(')==1 and cut.count('QUEUE_LOSS_NOTE(')==4
with tempfile.TemporaryDirectory() as td:
 p=Path(td);(p/'body.inl').write_text(cut)
 for opt in (0,2):
  subprocess.run([os.environ.get('CC','cc'),'-std=c11','-Wall','-Wextra','-Werror','-O'+str(opt),'-I'+str(p),'-I'+str(r/'src'),str(h/'proof.c'),'-o',str(p/'proof')],check=True)
  subprocess.run([str(p/'proof')],check=True)
