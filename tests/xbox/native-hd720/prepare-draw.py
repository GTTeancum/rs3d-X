#!/usr/bin/env python3
"""Fixture only. Use the real NV2A TL shader/packed vertex/material/state/draw
path. No game files. Change only mode ownership and raster bounds; leave the
public 480p production initialization and scissor behavior untouched."""
from pathlib import Path
import sys
a,b=map(Path,sys.argv[1:]);s=a.read_text()
def one(old,new):
 global s
 if s.count(old)!=1:raise SystemExit('unrecognized native draw source: '+old)
 s=s.replace(old,new)
one('#include "xbox/nv2a_draw.h"','#include "xbox/nv2a_draw.h"\n#include "xbox/hd720_slots.h"\n#include "xbox/hd720_sdk.h"')
one('if (!XVideoSetMode(640, 480, 32, REFRESH_DEFAULT))','VIDEO_MODE vm=XVideoGetMode();\n    if(extras || vm.width!=XHD_W || vm.height!=XHD_H || vm.bpp!=32 || vm.refresh!=60)')
one('s->scissor[0] + s->scissor[2] > 640 || s->scissor[1] + s->scissor[3] > 480', 's->scissor[0] + s->scissor[2] > XHD_W || s->scissor[1] + s->scissor[3] > XHD_H')
s+='''
#if defined(NXDK)
// Only the test's single-owner proof may call these leaves with a claimed,
// positively writable ring slot. Never substitute a 480p intermediate.
bool hd_fixture_begin(unsigned slot,bool clear,uint32_t color) {
 if(!initialized||frame_open||slot>=3)return false;
 finish_gpu(); pb_reset(); if(!pb_hd_target(slot))return false; // no retarget to live scanout
 uint32_t *p=pb_begin();
 p=pb_push1(p,NV097_SET_CONTROL0,NV097_SET_CONTROL0_STENCIL_WRITE_ENABLE|
     NV097_SET_CONTROL0_TEXTURE_PERSPECTIVE_ENABLE|NV097_SET_CONTROL0_Z_FORMAT_FIXED);
 pb_end(p);if(clear){pb_erase_depth_stencil_buffer(0,0,XHD_W,XHD_H);pb_fill(0,0,XHD_W,XHD_H,color);}
 finish_gpu();
 #if defined(RS3D_NV2A_STATE_CACHE)
 draw_state_valid=vertex_format_valid=false;
 #endif
 frame_open=true;return true;
}
bool hd_fixture_end(void){if(!initialized||!frame_open)return false;finish_gpu();frame_open=false;return true;}
void hd_fixture_fence(void){finish_gpu();}
#endif
'''
b.write_text(s)
