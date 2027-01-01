// Exact typed extent, refusal without writes, guest max 1024x1024x4, and
// inaccessible guard pages. No title data and no GPU dependencies.
#include "xbox/texture_clear_words.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__unix__)
#include <sys/mman.h>
#include <unistd.h>
#endif
static int check(unsigned char *p,size_t cap,size_t offset,size_t n,bool active)
{
    memset(p,0x91,cap);
    bool should=active&&n&&(n&3u)==0&&((uintptr_t)(p+offset)&3u)==0;
    bool got=xbox_TryZeroTextureWords(p+offset,n);
    if(got!=should)return 1;
    for(size_t i=0;i<cap;++i)if(p[i]!=((should&&i>=offset&&i-offset<n)?0:0x91))return 2;
    return 0;
}
int main(void)
{
#ifdef XBOX_NATIVE_TEXTURE_CLEAR_WORDS
    const bool active=true;
#else
    const bool active=false;
#endif
    if(xbox_TryZeroTextureWords(NULL,8)||xbox_TryZeroTextureWords(NULL,0))return 1;
    _Alignas(16) unsigned char small[448];unsigned cases=0;
    for(unsigned off=0;off<32;++off)for(unsigned n=0;n<=320;++n){
        if(check(small,sizeof small,off,n,active))return 2;++cases;
    }
#if defined(__unix__)
    long ps=sysconf(_SC_PAGESIZE);if(ps<1)return 3;
    size_t cap=4u*1024u*1024u;if(cap%ps)return 4;
    unsigned char *m=mmap(NULL,cap+2*ps,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(m==MAP_FAILED||mprotect(m,ps,PROT_NONE)||mprotect(m+ps+cap,ps,PROT_NONE))return 5;
    unsigned char *p=m+ps;const size_t sizes[]={0,1,3,4,8,12,60,64,65,128,1024,8192,16384,262144,4194304};
    for(unsigned i=0;i<sizeof sizes/sizeof sizes[0];++i){
        if(check(p,cap,cap-sizes[i],sizes[i],active)||check(p,cap,0,sizes[i],active))return 6;cases+=2;
    }
    if(munmap(m,cap+2*ps))return 7;
#endif
    printf("PASS texture clear enabled=%u %u range/unaligned/zero/guarded cases\n",active,cases);return 0;
}
