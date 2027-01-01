// V2 distinct dual-domain experiment after V1 rejected the clocks as interchangeable.
// Never convert one domain into the other; record both actual elapsed values for each arm.
// Bounded, single-image microbenchmark, no game inputs. The only timed
// operation apart from identical loop/arguments is an actual indirect call
// to one of two independently compiled production 88-byte comparisons.
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#ifdef RS3D_KEY88_BENCH_HOST
#include <stdio.h>
#include <time.h>
#include <unistd.h>
static uint64_t time_ns(clockid_t c){struct timespec t;clock_gettime(c,&t);return (uint64_t)t.tv_sec*1000000000u+t.tv_nsec;}
static uint64_t qpc(void){return time_ns(CLOCK_MONOTONIC_RAW);}
static uint64_t hz(void){return 1000000000u;}
static uint64_t interrupt100(void){return time_ns(CLOCK_MONOTONIC)/100;}
static void sleep_ms(unsigned m){usleep(m*1000u);}
#else
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
static uint64_t qpc(void){return KeQueryPerformanceCounter();}
static uint64_t hz(void){return KeQueryPerformanceFrequency();}
static uint64_t interrupt100(void){return KeQueryInterruptTime();}
static void sleep_ms(unsigned m){Sleep(m);}
#endif
extern uint32_t key88_bench_old(const void*,const void*);
extern uint32_t key88_bench_new(const void*,const void*);
extern uint32_t key88_bench_floor(const void*,const void*);
typedef uint32_t (*Cmp)(const void*,const void*);
enum { N=1024,NMATCH=(N*UINT64_C(753774)+844857/2)/844857,NMISS=N-NMATCH,
       NSC=3,NPAIR=6,GROUPS=7,HDR=36,SCWORDS=68,TAIL=HDR+NSC*SCWORDS,WORDS=TAIL+4 };
// Up to 110 new runs, each mutable offset 0 or 8 within independent 96-byte
// slots. Not a trace replay; equal fraction is rounded from the measured
// nine Fest windows. Mismatch offsets and run placement are synthetic.
typedef struct { uint8_t bytes[96]; } Slot;
static Slot lhs[NMISS+1] __attribute__((aligned(16))), rhs[NMISS+1] __attribute__((aligned(16)));
typedef struct {const uint8_t *l,*r;uint32_t eq;} Probe;
static Probe stream[N];static uint16_t shuffle[N];static uint8_t change[N];
volatile uint32_t xbox_key88_dual_receipt[WORDS],key88_bench_sink;
static uint32_t seed,checks;
static uint32_t prng(void){uint32_t x=seed;x^=x<<13;x^=x>>17;x^=x<<5;return seed=x;}
static uint8_t *left(unsigned s){return lhs[s].bytes+((s&1)*8);}
static uint8_t *right(unsigned s){return rhs[s].bytes+(((s>>1)&1)*8);}
static bool prepare(unsigned sc,volatile uint32_t *row)
{
    seed=0x51d276afu;memset(change,0,sizeof change);
    for(unsigned i=0;i<N;i++)shuffle[i]=i;
    for(unsigned i=N;i>1;i--){unsigned k=prng()%i;uint16_t tmp=shuffle[i-1];shuffle[i-1]=shuffle[k];shuffle[k]=tmp;}
    for(unsigned i=0;i<NMISS;i++)change[shuffle[i]]=1;
    for(unsigned k=0;k<88;k++)left(0)[k]=(uint8_t)prng();memcpy(right(0),left(0),88);
    const unsigned begin[GROUPS]={0,16,32,48,64,80,84},size[GROUPS]={16,16,16,16,16,4,4};
    uint32_t state=0,good=0,bad=0,fingerprint=2166136261u,alignments=0;
    for(unsigned i=0;i<N;i++){
        unsigned old=state;
        if(change[i]){
            ++state;memcpy(left(state),left(old),88);
            unsigned group=sc==1?0:sc==2?6:(state-1)%GROUPS;
            unsigned offset=begin[group]+prng()%size[group];left(state)[offset]^=(uint8_t)(1u<<(prng()%8));
            memcpy(right(state),left(state),88);++row[1+group];++bad;
        } else ++good;
        Probe p={left(old),right(state),!change[i]};stream[i]=p;
        if(p.l==p.r || (!!memcmp(p.l,p.r,88))==p.eq ||
           key88_bench_old(p.l,p.r)!=p.eq || key88_bench_new(p.l,p.r)!=p.eq)return false;
        alignments|=1u<<((((uintptr_t)p.l>>3)&1u)*2+(((uintptr_t)p.r>>3)&1u));
        fingerprint=(fingerprint^(uint32_t)change[i])*16777619u;++checks;
    }
    row[0]=sc;row[8]=alignments;row[9]=fingerprint;
    return good==NMATCH && bad==NMISS && state==NMISS && alignments==15;
}
static __attribute__((noinline)) uint32_t sweep(Cmp cmp,unsigned reps)
{
    // Keep one real indirect call ABI and one common sweep for both arms.
    __asm__ volatile("" : "+r"(cmp) : : "memory");
    uint32_t eq=0;
    for(unsigned k=0;k<reps;k++)for(unsigned j=0;j<N;j++)eq+=cmp(stream[j].l,stream[j].r);
    return eq;
}
typedef struct {uint32_t q,irq,qbefore,qafter;} Dual;
static uint64_t lastQ,lastIrq;
static bool sample(Cmp cmp,unsigned reps,unsigned expected,Dual *out)
{
    // Narrow QPC interval encloses just the common sweep. Interrupt ticks bracket
    // that interval. Record BOTH actual QPC costs of bracketing the interrupt
    // reads so readers can see the possible boundary skew, not silently subtract it.
    uint64_t qa=qpc(),ia=interrupt100(),qb=qpc();
    __asm__ volatile("":::"memory");uint32_t sum=sweep(cmp,reps);__asm__ volatile("":::"memory");
    uint64_t qc=qpc(),ib=interrupt100(),qd=qpc();
    key88_bench_sink+=sum;
    if(sum!=reps*expected||qa<lastQ||ia<lastIrq||qb<qa||qc<=qb||qd<qc||ib<ia||
       qd-qa>UINT32_MAX||ib-ia>UINT32_MAX)return false;
    lastQ=qd;lastIrq=ib;
    *out=(Dual){(uint32_t)(qc-qb),(uint32_t)(ib-ia),(uint32_t)(qb-qa),(uint32_t)(qd-qc)};
    return true;
}
static void wr(volatile uint32_t *to,const Dual *s){to[0]=s->q;to[1]=s->irq;to[2]=s->qbefore;to[3]=s->qafter;}
static bool warm(Cmp f,Cmp s){return sweep(s,1)==NMATCH&&sweep(f,1)==NMATCH;}
static void sort64(uint32_t v[64]){for(unsigned i=1;i<64;i++){uint32_t k=v[i];int j=(int)i-1;while(j>=0&&v[j]>k){v[j+1]=v[j];--j;}v[j+1]=k;}}
static bool overhead(uint64_t(*clock)(void),volatile uint32_t *o)
{
    uint32_t v[64];uint64_t prev=clock();
    for(unsigned i=0;i<64;i++){uint64_t a=clock(),b=clock();if(a<prev||b<a||b-a>UINT32_MAX)return false;v[i]=(uint32_t)(b-a);prev=b;}
    sort64(v);o[0]=v[0];o[1]=v[32];o[2]=v[60];o[3]=v[63];return true;
}
static unsigned run(void)
{
    volatile uint32_t *r=xbox_key88_dual_receipt;
    r[0]=UINT32_C(0x4b384432);r[1]=2;r[2]=N;r[3]=NMATCH;r[4]=NMISS;r[5]=NSC;r[6]=NPAIR;
    uint64_t f=hz();r[7]=(uint32_t)f;r[8]=(uint32_t)(f>>32);if(f<1000||f>UINT32_MAX||hz()!=f)return 1;
    if(!overhead(qpc,r+9)||!overhead(interrupt100,r+13))return 2;
    // Min *observed* non-zero interrupt step, not a claim about true resolution.
    // Poll in bounded batches until several actual positive interrupt increments.
    uint64_t start=qpc(),prevQ=start,prevI=interrupt100();uint32_t minI=UINT32_MAX,maxI=0,pos=0;
    for(unsigned n=0;n<1000000 && pos<16;n++){
        uint64_t i=interrupt100();if(i<prevI||i-prevI>UINT32_MAX)return 3;
        if(i>prevI){uint32_t step=(uint32_t)(i-prevI);if(step<minI)minI=step;if(step>maxI)maxI=step;++pos;prevI=i;}
        if(!(n&127u)){uint64_t q=qpc();if(q<prevQ)return 3;prevQ=q;if(q-start>f/2)break;}
    }
    r[17]=pos?minI:0;r[18]=maxI;r[19]=pos;if(pos<4||!minI||minI>1000000u)return 4;
    // V1 proved clocks need not agree in this VM; retain the measured ratio
    // for the SAME idle interval, require plausible progress separately, and
    // NEVER use the idle ratio to convert or "correct" any hot-loop sample.
    uint64_t i0=interrupt100(),q0=qpc();sleep_ms(80);uint64_t q1=qpc(),i1=interrupt100();
    if(q1<=q0||i1<=i0||q1-q0>UINT32_MAX||i1-i0>UINT32_MAX)return 5;
    r[20]=(uint32_t)(q1-q0);r[21]=(uint32_t)(i1-i0);
    if(r[20]<f/100||r[20]>f*4||r[21]<100000u||r[21]>40000000u)return 6;
#ifdef RS3D_KEY88_BENCH_HOST
    uint64_t needQ=f/2000,needI=5000; // protocol-only fast host: no timing claim
#else
    uint64_t needQ=f/12,needI=600000; // >=83.3 QPC-ms AND >=60 interrupt-ms
#endif
    uint64_t qFloor=200u*((uint64_t)r[11]+1),iFloor=200u*((uint64_t)r[15]+1);
    if(needQ<qFloor)needQ=qFloor;if(needI<iFloor)needI=iFloor;
    if(needI<48u*(uint64_t)minI)needI=48u*(uint64_t)minI;
    if(needQ>UINT32_MAX||needI>UINT32_MAX)return 7;
    r[22]=(uint32_t)needQ;r[23]=(uint32_t)needI;
    unsigned reps=16;uint32_t cal[SCWORDS]={0};
    if(!prepare(0,cal))return 8;checks=0;
    for(;;){
        if(!warm(key88_bench_old,key88_bench_new))return 9;
        Dual a,b;
        if(!sample(key88_bench_old,reps,NMATCH,&a)||!sample(key88_bench_new,reps,NMATCH,&b))return 10;
        r[32]=a.q;r[33]=a.irq;r[34]=b.q;r[35]=b.irq;
        if(a.q>=needQ&&b.q>=needQ&&a.irq>=needI&&b.irq>=needI)break;
        if(reps==2048)return 11;reps*=2;
    }
    r[24]=reps;r[25]=N*reps;r[26]=N*reps*NSC*NPAIR*2u;r[28]=NMATCH*reps;r[29]=NSC*NPAIR*2u*NMATCH*reps;r[30]=WORDS;
    for(unsigned sc=0;sc<NSC;sc++){
        volatile uint32_t *row=r+HDR+sc*SCWORDS;
        if(!prepare(sc,row))return 12+sc;row[11]=NPAIR;
        Dual floor;if(!sample(key88_bench_floor,reps,N,&floor))return 15+sc;wr(row+12,&floor);
        for(unsigned p=0;p<NPAIR;p++){
            unsigned swap=(sc+p)&1;row[10]|=swap<<p;
            Cmp first=swap?key88_bench_new:key88_bench_old,second=swap?key88_bench_old:key88_bench_new;
            if(!warm(first,second))return 18+sc;
            Dual a,b;if(!sample(first,reps,NMATCH,&a)||!sample(second,reps,NMATCH,&b))return 21+sc;
            wr(row+20+8*p,swap?&b:&a);wr(row+24+8*p,swap?&a:&b);
            // All actual arms must be long relative to independent resolution
            // and timer call costs. Preserve raw samples even if a gate fails.
            if(a.q<needQ/2||b.q<needQ/2||a.irq<needI/2||b.irq<needI/2)return 24+sc;
            if((uint64_t)a.qbefore+a.qafter>a.q/20u||(uint64_t)b.qbefore+b.qafter>b.q/20u)return 27+sc;
        }
        if(!sample(key88_bench_floor,reps,N,&floor))return 30+sc;wr(row+16,&floor);
    }
    r[27]=checks;r[TAIL]=key88_bench_sink;r[31]=0x32434c4bu;
    if(checks!=N*NSC||r[HDR+9]!=UINT32_C(0xf3e11109)||
       r[HDR+9]!=r[HDR+SCWORDS+9]||r[HDR+9]!=r[HDR+SCWORDS*2+9])return 33;
    uint32_t expected=(4u*reps-32u)*NMATCH+NSC*2u*reps*N+NSC*NPAIR*2u*reps*NMATCH;
    if(key88_bench_sink!=expected)return 34;
    r[TAIL+1]=UINT32_C(0x454e4432);return 0;
}
int main(void){
    unsigned err=run();xbox_key88_dual_receipt[TAIL+2]=err;xbox_key88_dual_receipt[TAIL+3]=err?0x4641494cu:0x50415353u;
#ifdef RS3D_KEY88_BENCH_HOST
    fwrite((void*)xbox_key88_dual_receipt,4,WORDS,stdout);return err!=0;
#else
    for(;;)Sleep(1000);
#endif
}
