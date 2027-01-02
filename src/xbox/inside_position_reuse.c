#include "xbox/inside_position_reuse.h"
#ifdef XBOX_INSIDE_POSITION_REUSE
// A separate specialization of the SAME platform clip source. The ordinary
// public function and its object remain unchanged, including its fault path.
#define RS3D_PRIVATE_INSIDE_POSITION_BODY 1
#include "modern_clip.c"

bool xbox_InsidePositionForRun(XboxInsidePositionRun* run,const ModernDraw* d,const ModernVert in[3],D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX],uint32_t* count)
{
    if(!d||!in||!out||!count||d->clipSpace!=1||!run){
        if(run)run->generation=0;
        return xbox_ModernClipTriangle(d,in,out,count);
    }
    uint32_t mx;uint16_t cw;
    __asm__ volatile("stmxcsr %0; fnstcw %1":"=m"(mx),"=m"(cw)::"memory");
    // With any unmasked trap use the literal, unmodified ordinary function.
    // DAZ, FTZ and every rounding setting are part of distinct MXCSR keys.
    if((mx&0x1f80u)!=0x1f80u||(cw&63u)!=63u){run->generation=0;return xbox_ModernClipTriangle(d,in,out,count);}
    const bool ok=xbox_inside_position_body(run,d,in,out,count,mx);
    if(!ok)run->generation=0;
    return ok;
}
#endif
