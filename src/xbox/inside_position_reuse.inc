// Internal implementation included only in the opt-in specialization. Entries
// describe a *successful wholly-inside* corner. No clipped, failed or partial
// primitive seeds an entry. No stored caller pointer and no saved color/UV/fog.
#include <stddef.h>
_Static_assert(offsetof(ClipVertex,px)==0&&offsetof(ClipVertex,py)==4&&offsetof(ClipVertex,depth)==8&&offsetof(ClipVertex,w)==12,"four homogeneous words");
_Static_assert(offsetof(D3DTLVERTEX,sx)==0&&offsetof(D3DTLVERTEX,sy)==4&&offsetof(D3DTLVERTEX,sz)==8&&offsetof(D3DTLVERTEX,rhw)==12,"four projected words");
enum{XIP_COUNT=128};
typedef struct { uint32_t gen,mx,key[4],value[4]; } XipEntry;
typedef struct { uint32_t key[4],slot; } XipProbe;
static XipEntry xip_table[XIP_COUNT];
_Static_assert(sizeof xip_table==5120,"bounded cache size");
static uint32_t xip_generation;
static uint32_t xip_rot(uint32_t a,unsigned n){return(a<<n)|(a>>(32-n));}
static uint32_t xip_new(void){if(++xip_generation==0){memset(xip_table,0,sizeof xip_table);xip_generation=1;}return xip_generation;}
#ifdef RS3D_TEST_INSIDE_POSITION_HOOK
extern void RS3D_TEST_INSIDE_POSITION_HOOK(unsigned mask,unsigned inserted);
#define XIP_NOTE(m,s) RS3D_TEST_INSIDE_POSITION_HOOK((m),(s))
#else
#define XIP_NOTE(m,s) ((void)0)
#endif
static bool xip_find(uint32_t g,const ClipVertex* v,uint32_t mx,XipProbe* p)
{
    __builtin_memcpy(p->key,(const void*)v,16);
    uint32_t h=(p->key[0]+xip_rot(p->key[1],7))^(xip_rot(p->key[2],13)+xip_rot(p->key[3],19));
    p->slot=((h^(h>>16))*0x9e3779b1u)>>(32-7);
    const XipEntry* e=xip_table+p->slot;
    if(e->gen!=g||((e->mx^mx)&~63u)||(e->mx&63u&~mx))return false;
    if((e->key[0]^p->key[0])|(e->key[1]^p->key[1])|(e->key[2]^p->key[2])|(e->key[3]^p->key[3]))return false;
    return true; /* no cache entry can mutate until all three projections finish */
}
static void xip_store(uint32_t g,const XipProbe* p,const D3DTLVERTEX* result,uint32_t mx)
{
    XipEntry* e=xip_table+p->slot;
    __builtin_memcpy(e->key,p->key,16);__builtin_memcpy(e->value,(const void*)result,16);e->mx=mx;e->gen=g;
}
