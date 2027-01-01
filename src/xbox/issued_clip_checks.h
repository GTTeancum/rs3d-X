// Private implementation. D3DTLVERTEX, float_bits.h and integer types must
// already be in scope. The general validator is shared by external callers
// and rare issued packets; no separate, approximate exceptional-value policy.
#pragma once
static __attribute__((noinline)) bool strict_clip_valid(const D3DTLVERTEX *v,uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
        if (!xbox_Finite32(v[i].sx) || !xbox_Finite32(v[i].sy) || !xbox_Finite32(v[i].sz) ||
            !xbox_Finite32(v[i].rhw) || v[i].rhw <= 0 || v[i].sz < 0 || v[i].sz > 1 ||
            !xbox_Finite32(v[i].tu) || !xbox_Finite32(v[i].tv))
            return false;
    return true;
}

static inline uint32_t issued_clip_bits(const float *f)
{
    uint32_t w;__builtin_memcpy(&w,f,sizeof w);return w;
}

static inline bool issued_clip_valid(const D3DTLVERTEX *v,uint32_t count)
{
    for(uint32_t i=0;i<count;++i){
        const uint32_t w=issued_clip_bits(&v[i].rhw),z=issued_clip_bits(&v[i].sz);
        // Ordinary, strictly positive *normal* RHW and either +0 or
        // normal positive [0,1] depth. All original ordered comparisons on
        // this domain are exact, even under FTZ, DAZ or different rounding.
        // For every other bit pattern execute the entire old ordered predicate
        // from its beginning: denormal/status behavior and failure stay exact.
        if(w-0x00800000u>=0x7f000000u || z>0x3f800000u ||
           (z && z<0x00800000u))return strict_clip_valid(v,count);
        // A real homogeneous edge can overflow u/v during interpolation.
        // Color/fog and packet state are not used to claim vertex validity.
        if(!xbox_Finite32(v[i].tu)||!xbox_Finite32(v[i].tv))return false;
    }
    return true;
}
