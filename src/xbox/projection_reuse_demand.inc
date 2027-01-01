// Included in the passive render observer TU only. Single serialized HAL owner.
// Never substitutes an output or bypasses any validation, clipping or GPU operation.
#include <stddef.h>
#include <string.h>
#include <limits.h>
_Static_assert(sizeof(ModernVert)==36 && sizeof(D3DTLVERTEX)==32,"native rows");
_Static_assert(offsetof(ModernDraw,first)==88,"complete bitwise state prefix");
enum { XPR_SIZE=256, XPR_MASK=XPR_SIZE-1 };
typedef struct { uint32_t mx; uint16_t cw,sw; } XprEnv;
typedef struct { uint32_t generation; XprEnv after; ModernVert src; D3DTLVERTEX out; } XprEntry;
_Static_assert(sizeof(XprEntry)*XPR_SIZE<=24u*1024u,"bounded passive table");
typedef struct { uint32_t generation;XprEnv after;uint32_t in[4],out[4],fog; } XprPosition;
_Static_assert(offsetof(D3DTLVERTEX,sx)==0 && offsetof(D3DTLVERTEX,rhw)==12 &&
               offsetof(D3DTLVERTEX,color)==16 && offsetof(D3DTLVERTEX,specular)==20 &&
               offsetof(D3DTLVERTEX,tu)==24 && offsetof(D3DTLVERTEX,tv)==28,"TL field layout");
static XprEntry pr_tab[XPR_SIZE];
static XprPosition pr_pos[XPR_SIZE];
_Static_assert(sizeof pr_pos+sizeof pr_tab<=36u*1024u,"bounded total passive cache");
static uint32_t pr_gen,pr_serial,pr_depth;
static unsigned pr_chosen,pr_bad,pr_armed,pr_tag,pr_state;
unsigned xbox_pr_active;
static unsigned char pr_prefix[offsetof(ModernDraw,first)];
static const ModernVert *pr_input;
static const ModernDraw *pr_draw;
static XprEnv pr_before;
static XboxProjectionDemand pr_work,pr_acc;
static void pr_add(uint32_t* dst,uint32_t n,uint32_t* sat)
{
    if(n>UINT32_MAX-*dst){*dst=UINT32_MAX;*sat=1;}else *dst+=n;
}
#define PR_WADD(field,n) pr_add(&(pr_work.field),(n),&pr_work.saturated)
#define PR_AADD(field,n) pr_add(&(pr_acc.field),(n),&pr_acc.saturated)
static XprEnv pr_env(void)
{
    XprEnv e;
#ifdef RS3D_TEST_PROJECTION_REUSE_ENV
    extern void xbox_test_pr_env(uint32_t*,uint16_t*,uint16_t*);
    xbox_test_pr_env(&e.mx,&e.cw,&e.sw);
#else
    __asm__ volatile("stmxcsr %0; fnstcw %1; fnstsw %2":"=m"(e.mx),"=m"(e.cw),"=m"(e.sw)::"memory");
#endif
    return e;
}
// A hit must not hide a sticky exception that was clear on entry. A prior
// whole-triangle snapshot is deliberately more restrictive than per-corner.
// Unmasked exceptions, rounding/precision/DAZ/FTZ changes are never qualified.
static unsigned pr_safe(XprEnv saved,XprEnv now)
{
    return (saved.mx&~63u)==(now.mx&~63u)&&saved.cw==now.cw&&
           (now.mx&0x1f80u)==0x1f80u&&(now.cw&63u)==63u&&
           !(saved.mx&63u&~now.mx)&&!(saved.sw&63u&~now.sw);
}
static uint32_t pr_hash(const ModernVert* src,unsigned words)
{
    uint32_t h=2166136261u;
    for(unsigned i=0;i<words;i++){uint32_t w; memcpy(&w,(const unsigned char*)src+i*4,4);h=(h^w)*16777619u;}
    h^=h>>16;h*=0x7feb352du;h^=h>>15;
    return h&XPR_MASK;
}
static uint32_t pr_slot(const ModernVert* v){return pr_hash(v,9);}
static void pr_advance(void)
{
    if(++pr_gen==0){memset(pr_tab,0,sizeof pr_tab);memset(pr_pos,0,sizeof pr_pos);pr_gen=1;}
}
void xbox_pr_open(void)
{
    if(pr_depth++!=0){if(pr_chosen){pr_bad=1;PR_AADD(nested,1);xbox_pr_active=0;}return;}
    // First submit of the first block; rotate by 13 within successive blocks.
    const uint32_t seq=pr_serial++;
    pr_chosen=(seq&31u)==(((seq>>5)*13u)&31u);PR_AADD(submits,1);
    pr_bad=pr_armed=pr_state=0;pr_draw=NULL;pr_input=NULL;
    if(pr_chosen){pr_work=(XboxProjectionDemand){0};PR_AADD(sampled,1);pr_advance();}
    xbox_pr_active=pr_chosen;
}
void xbox_pr_close(unsigned ok)
{
    if(!pr_depth)return;
    if(--pr_depth)return;
    xbox_pr_active=0;pr_input=NULL;pr_draw=NULL;
    if(!pr_chosen)return;
    if(!ok||pr_bad||pr_armed){PR_AADD(dropped,1);return;}
    PR_AADD(complete,1);
#define PR_F(x) PR_AADD(x,pr_work.x)
    PR_F(runs);PR_F(resets);PR_F(state_changes);PR_F(corners);PR_F(raw_hits);
    PR_F(compatible);PR_F(exact);PR_F(conflicting);PR_F(fallback_all3);PR_F(collisions);
    PR_F(pos_hits);PR_F(pos_compatible);PR_F(pos_exact);PR_F(pos_conflicting);PR_F(pos_fallback_all3);PR_F(pos_collisions);PR_F(payload_differ);
    for(unsigned i=0;i<4;i++){PR_F(pos_hist[i]);PR_F(route[i]);PR_F(world_hist[i]);PR_F(inside_hist[i]);}
    if(pr_work.saturated)pr_acc.saturated=1;
#undef PR_F
}
void xbox_pr_run(const ModernDraw* d)
{
    if(!d||pr_armed){pr_bad=1;return;}
    PR_WADD(runs,1);pr_advance();pr_draw=d;pr_state=1;
    memcpy(pr_prefix,d,sizeof pr_prefix);
}
void xbox_pr_reset(void)
{
    // Successful external packet call; no qualification outlives it.
    if(pr_armed){pr_bad=1;return;}
    PR_WADD(resets,1);pr_advance();pr_state=0;
}
void xbox_pr_arm(const ModernDraw* d,const ModernVert* in)
{
    if(pr_armed||!d||!in||d!=pr_draw){pr_bad=1;return;}
    if(!pr_state||memcmp(pr_prefix,d,sizeof pr_prefix)){
        if(pr_state)PR_WADD(state_changes,1);
        pr_advance();memcpy(pr_prefix,d,sizeof pr_prefix);pr_state=1;
    }
    pr_input=in;pr_armed=1;pr_tag=XPR_ROUTES;pr_before=pr_env();
}
void xbox_pr_route(const ModernDraw* d,const ModernVert* in,unsigned tag)
{
    // Standalone clip tests and any unrelated call are not observed.
    if(!pr_armed||pr_draw!=d||pr_input!=in)return;
    if(tag>=XPR_ROUTES||pr_tag!=XPR_ROUTES){pr_bad=1;return;}
    pr_tag=tag;
}
void xbox_pr_seen(const ModernDraw* d,const ModernVert* in,const D3DTLVERTEX* out,uint32_t n)
{
    if(!pr_armed||pr_draw!=d||pr_input!=in||pr_tag>=XPR_ROUTES){pr_bad=1;return;}
    const unsigned tag=pr_tag;
    pr_armed=0;pr_input=NULL;
    if(!out||((tag==XPR_SCREEN||tag==XPR_INSIDE)&&n!=3)||(tag==XPR_EMPTY&&n!=0)||
       (tag==XPR_CUT&&(!n||n%3||n>21u))||((tag==XPR_SCREEN)!=(d->clipSpace==0))){
        pr_bad=1;return;
    }
    PR_WADD(route[tag],1);
    if(tag==XPR_SCREEN)return;
    XprEnv post=pr_env();
    const unsigned stable=pr_safe(pr_before,post)&&pr_safe(post,pr_before);
    // Do not publish an all-three candidate if this execution introduced
    // an exception flag, even where older witnesses had no such flags.
    uint32_t pos_slots[3];unsigned pos_good=0;
    for(unsigned i=0;i<3;i++){
        unsigned s=pos_slots[i]=pr_hash(&in[i],4);const XprPosition* q=&pr_pos[s];
        if(tag==XPR_INSIDE && (out[i].color!=in[i].tl.color||memcmp(&out[i].tu,&in[i].tl.tu,8)))PR_WADD(payload_differ,1);
        if(q->generation!=pr_gen)continue;
        if(memcmp(q->in,&in[i].tl,16)){PR_WADD(pos_collisions,1);continue;}
        PR_WADD(pos_hits,1);
        if(!stable||!pr_safe(q->after,pr_before))continue;
        PR_WADD(pos_compatible,1);
        if(tag==XPR_INSIDE){
            if(!memcmp(q->out,&out[i],16)&&q->fog==out[i].specular){PR_WADD(pos_exact,1);pos_good++;}
            else PR_WADD(pos_conflicting,1);
        }else pos_good++;
    }
    if(tag==XPR_INSIDE)PR_WADD(pos_hist[pos_good],1);
    else if(pos_good==3)PR_WADD(pos_fallback_all3,1);
    uint32_t slots[3];unsigned good=0;
    for(unsigned i=0;i<3;i++){
        const uint32_t s=slots[i]=pr_slot(&in[i]);const XprEntry* e=&pr_tab[s];
        PR_WADD(corners,1);
        if(e->generation!=pr_gen)continue;
        if(memcmp(&e->src,&in[i],sizeof in[i])){PR_WADD(collisions,1);continue;}
        PR_WADD(raw_hits,1);
        if(!stable||!pr_safe(e->after,pr_before))continue;
        PR_WADD(compatible,1);
        if(tag==XPR_INSIDE){
            if(!memcmp(&e->out,&out[i],sizeof out[i])){PR_WADD(exact,1);good++;}
            else PR_WADD(conflicting,1);
        }else good++;
    }
    PR_WADD(world_hist[good],1);
    if(tag==XPR_INSIDE)PR_WADD(inside_hist[good],1);
    else if(good==3)PR_WADD(fallback_all3,1);
    // The three lookups above see strictly earlier triangles. Never seed
    // from a clipped fan (including one that happens to emit three rows).
    if(tag==XPR_INSIDE){
        for(unsigned i=0;i<3;i++){
            XprPosition* q=&pr_pos[pos_slots[i]];q->generation=pr_gen;q->after=post;
            memcpy(q->in,&in[i].tl,16);memcpy(q->out,&out[i],16);q->fog=out[i].specular;
            XprEntry* e=&pr_tab[slots[i]];e->generation=pr_gen;e->after=post;
            memcpy(&e->src,&in[i],sizeof e->src);memcpy(&e->out,&out[i],sizeof e->out);
        }
    }
}
XboxProjectionDemand xbox_pr_take(void)
{
    // Called at 30 authored flips; no partial sample can be committed.
    XboxProjectionDemand r=pr_acc;pr_acc=(XboxProjectionDemand){0};return r;
}
#undef PR_WADD
#undef PR_AADD
