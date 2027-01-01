#!/usr/bin/env python3
"""Compile the actual terrain adaptation and original LOD bodies with synthetic state."""
import os
import pathlib
import subprocess
import tempfile

root = pathlib.Path(__file__).resolve().parents[3]
def body(path, start, hook):
    text = (root / path).read_text()
    return text[text.index(start):text.index(hook, text.index(start))]

base = """
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <math.h>
#include <string.h>
typedef float f32;
typedef uint8_t u8;
typedef uint32_t u32;
#define __cdecl
static f32 g_detailLow,g_detailHigh,g_detailLowPrev,g_detailHighPrev;
static f32 g_WorldDistNear,g_WorldDistFar,g_WorldViewDist,g_WorldLodHighY=2,g_WorldLodLowY=-8;
static f32 g_WorldFogDist2,g_WorldFogBase=0.9f;
static u32 g_CurrentLevelId;
enum {LEVEL_NONNAH=2,LEVEL_TALORAAN=10,LEVEL_TEST=19};
static struct {struct {struct {f32 y;} t;} view;} cam;
#define g_ViewCamera (&cam)
typedef struct {f32 zFar;} HalView;
static void World_SetDetail_Raw(u32 a,u32 b) {
    memcpy(&g_WorldDistNear,&a,4); memcpy(&g_WorldDistFar,&b,4);
}
"""
adapt=body("src/main/misc.c","u8 Particle_AdaptDetailLevel(","RE_HOOK(0x00474DED")
lod=body("src/world/world_pc.c","void __cdecl World_UpdateLod(","RE_HOOK(0x004D8AAF")
main = """
int main(void) {
#if defined(NXDK) && defined(RS3D_STOCK_MAX_DRAW_DISTANCE)
    const f32 times[]={0,1.0f/100,1.0f/20,1.0f/15,1.0f/5,1,INFINITY,NAN};
    for(unsigned i=0;i<sizeof times/sizeof *times;i++) {
        g_detailLow=14.8f; g_detailHigh=15.2f;
        assert(Particle_AdaptDetailLevel(times[i])==1);
        assert(g_detailLowPrev==14.8f && g_detailHighPrev==15.2f);
        assert(g_detailLow==16 && g_detailHigh==24);
        assert(g_WorldDistNear==16 && g_WorldDistFar==24);
        assert(Particle_AdaptDetailLevel(times[i])==0);
        HalView v; g_CurrentLevelId=0;
        cam.view.t.y=5; World_UpdateLod(&v);
        assert(g_WorldViewDist==16 && v.zFar==26);
        cam.view.t.y=-10; World_UpdateLod(&v);
        // Retail high>low threshold ordering selects near even here.
        assert(g_WorldViewDist==16 && v.zFar==26);
        // Exercise the actual far branch only with ordered test thresholds.
        g_WorldLodHighY=-8; g_WorldLodLowY=2;
        World_UpdateLod(&v);
        assert(g_WorldViewDist==24 && v.zFar==38);
        g_WorldLodHighY=2; g_WorldLodLowY=-8;
        g_CurrentLevelId=LEVEL_TALORAAN; World_UpdateLod(&v);
        assert(g_WorldViewDist==22 && v.zFar==35);
        g_CurrentLevelId=LEVEL_NONNAH; World_UpdateLod(&v);
        assert(g_WorldFogDist2==0);
    }
#else
    g_detailLow=16;g_detailHigh=24;
    assert(Particle_AdaptDetailLevel(0.2f)==1);
    assert(g_detailHigh<24 && g_detailHigh>23.7f && g_WorldDistFar==g_detailHigh);
    assert(g_detailLow==16);
#endif
}
"""
with tempfile.TemporaryDirectory() as d:
    p=pathlib.Path(d)/"test.c"; p.write_text(base+adapt+lod+main)
    for flags in [[], ["-DNXDK"], ["-DRS3D_STOCK_MAX_DRAW_DISTANCE"], ["-DNXDK","-DRS3D_STOCK_MAX_DRAW_DISTANCE"]]:
        exe=pathlib.Path(d)/"test"
        subprocess.run([os.getenv("CC","cc"),"-std=c11","-O2","-fno-strict-aliasing",*flags,str(p),"-o",str(exe)],check=True)
        subprocess.run([str(exe)],check=True)
print("PASS: native fixed targets, original projection/special cases, and three adaptive control configurations")
