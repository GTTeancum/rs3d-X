"""Isolate the existing reservation and fan functions verbatim, not a second allocator."""
from pathlib import Path
import sys
a=Path(sys.argv[1]).read_text()
def cut(left,right):
    if a.count(left)!=1 or a.count(right)!=1: raise ValueError((left,right))
    return a[a.index(left):a.index(right)]
body=cut('// What this frame draws.','#if defined(RS3D_TEST_TERRAIN_KEY_NATIVE)\nextern uint32_t xbox_test_use_terrain_base;')+cut('static void Fan(const ModernDraw*','// A convex polygon in the')
assert body.count('static ModernVert* Reserve(')==1 and body.count('static void Fan(')==1
Path(sys.argv[2]).write_text(body)
