#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>
#include "api.h"
#include "xbox/draw_key_equal.h"
typedef struct QueueUnusedLitCorner LitCorner; /* native Fan never dereferences optional lighting metadata */
static void *queue_realloc(void *,size_t);
#define realloc queue_realloc
#include "queue-body.inl"
#undef realloc
static unsigned mode,vertG,runG,vertF,runF,tries,wrong;
static size_t lastV,lastR;
static void *queue_realloc(void *p,size_t n)
{
    /* Reserve allocates vertex storage before draw storage, even on failure. */
    int v=p ? p==(void*)s_out : s_out==NULL;
    if(p && !v && p!=(void*)s_draws)++wrong;
    size_t old=v ? (size_t)s_outMax*sizeof*s_out : (size_t)s_drawMax*sizeof*s_draws;
    size_t *seen=v?&lastV:&lastR;
    if(mode==1 && *seen!=n) {
        *seen=n;
        if(v)++vertF;else ++runF;
        return NULL;                       /* genuine preallocation failure arm */
    }
    void *q;
    if(mode==1) {
        q=malloc(n);                       /* force movement for every growth */
        if(q && p) {memcpy(q,p,old);free(p);}
    } else q=realloc(p,n);                 /* ordinary actual host/NXDK allocator */
    if(q && old) {if(v)++vertG;else ++runG;}
    return q;
}
static void reset(unsigned m)
{
    free(s_out);free(s_draws);s_out=NULL;s_draws=NULL;
    s_outMax=s_drawMax=s_outCount=s_drawCount=0;
    mode=m;vertG=runG=vertF=runF=tries=wrong=0;lastV=lastR=0;
}
static void next(void) {s_outCount=s_drawCount=0;} /* same retained-list counters as modern_RenderFrame */
static void emit(const ModernDraw *k,const D3DTLVERTEX *v,unsigned n)
{
    u32 nv=s_outCount,nr=s_drawCount,faults=vertF+runF;
    for(unsigned retry=0;retry<3;retry++){
        Fan(k,v,n,NULL,-1,NULL);            /* identical production producer */
        if(s_outCount!=nv) {
            if(s_outCount!=nv+3*(n-2)||s_drawCount<nr||s_drawCount>nr+1)++wrong;
            return;
        }
        if(mode!=1||vertF+runF!=++faults||s_drawCount!=nr) {++wrong;return;}
        ++tries;                           /* only fixture retries its injected fault explicitly */
    }
    ++wrong;
}
static QueueSnap snap(void)
{
    return (QueueSnap){s_out,s_draws,s_outCount,s_drawCount,s_outMax,s_drawMax,vertG,runG,vertF,runF,tries,wrong};
}
const QueueFns ARM_API={reset,next,emit,snap};
