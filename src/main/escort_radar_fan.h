#ifndef RS3D_TEST_ESCORT_RADAR_FAN_H
#define RS3D_TEST_ESCORT_RADAR_FAN_H
// Opt-in controller replay receipt, never a production AI or a world-state query.
// Actual final eight terrain-fan UV triangles only. Texture pixel-centre
// membership is not a screenshot, a confirmed line of sight, or an object ID.
#include <stdint.h>
typedef struct RsEscortFanFace {
    int32_t x[3], y[3], lo[2], hi[2];
    int64_t area;
} RsEscortFanFace;
static inline int64_t rsf_side(int32_t ax,int32_t ay,int32_t bx,int32_t by,int32_t px,int32_t py)
{
    return (int64_t)(bx-ax)*(py-ay)-(int64_t)(by-ay)*(px-ax);
}
static inline void rsf_face(RsEscortFanFace *f,const int16_t uv[3][2],unsigned alpha)
{
    f->area=0;
    if(!alpha) return;
    for(unsigned j=0;j<3;j++){
        // modern_TexInfo maps 64x64: ((q/4096 + .5/63) * 63/64).
        // Subtract the physical half-texel to measure from centre to centre:
        // the centre at integer CI4 pixel x corresponds to 4096*x.
        f->x[j]=(int32_t)uv[j][0]*63;f->y[j]=(int32_t)uv[j][1]*63;
        if(!j){f->lo[0]=f->hi[0]=f->x[0];f->lo[1]=f->hi[1]=f->y[0];}
        if(f->x[j]<f->lo[0])f->lo[0]=f->x[j];
        if(f->x[j]>f->hi[0])f->hi[0]=f->x[j];
        if(f->y[j]<f->lo[1])f->lo[1]=f->y[j];
        if(f->y[j]>f->hi[1])f->hi[1]=f->y[j];
        // Authored 0.45-radius fan. Refuse ambiguous/malformed UVs that
        // would require guessing between periodic images of a texel.
        if(j && ((int32_t)uv[j][0]-(int32_t)uv[0][0]>=2048 ||
                 (int32_t)uv[j][0]-(int32_t)uv[0][0]<=-2048 ||
                 (int32_t)uv[j][1]-(int32_t)uv[0][1]>=2048 ||
                 (int32_t)uv[j][1]-(int32_t)uv[0][1]<=-2048))return;
    }
    f->area=rsf_side(f->x[0],f->y[0],f->x[1],f->y[1],f->x[2],f->y[2]);
}
static inline int32_t rsf_place(unsigned p,int32_t c)
{
    return c+(int32_t)(((uint32_t)(4096u*p-(uint32_t)c+131072u))&262143u)-131072;
}
static inline int rsf_in_face(const RsEscortFanFace *f,unsigned x,unsigned y)
{
    if(!f->area||x>=64u||y>=64u)return 0;
    int32_t a=rsf_place(x,f->x[0]),b=rsf_place(y,f->y[0]);
    if(a<f->lo[0]||a>f->hi[0]||b<f->lo[1]||b>f->hi[1])return 0;
    int64_t c0=rsf_side(f->x[0],f->y[0],f->x[1],f->y[1],a,b);
    int64_t c1=rsf_side(f->x[1],f->y[1],f->x[2],f->y[2],a,b);
    int64_t c2=rsf_side(f->x[2],f->y[2],f->x[0],f->y[0],a,b);
    // The rim must be strictly interior; the other two edges are addressed
    // by adjacent fan triangles. Never count a degenerate/zero-alpha face.
    if(f->area<0)return c0<=0 && c1<0 && c2<=0;
    return c0>=0 && c1>0 && c2>=0;
}
static inline int rsf_in_fan(const RsEscortFanFace f[8],unsigned x,unsigned y)
{
    for(unsigned i=0;i<8;i++)if(rsf_in_face(&f[i],x,y))return 1;
    return 0;
}
#endif
