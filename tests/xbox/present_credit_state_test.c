// Donor-free synthetic ring/IRQ tests for the exact header used by the Xbox.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "xbox/present_credit.h"
#define BASE 0x02000000u
#define B(i) (BASE+((uint32_t)(i))*XBOX_PACE_SPAN)
static unsigned long checks;
#define CHECK(x) do{++checks;assert(x);}while(0)
static XboxPaceScan k(uint32_t tick,int index){return (XboxPaceScan){tick,B(index),true};}
static XboxPaceState fresh(void){
    XboxPaceState s;xbox_PaceInit(&s,640,480,2560,k(40,0),B(1));
    CHECK(s.valid && s.next==1 && !s.sequence);return s;
}
static void deterministic(void){
    XboxPaceState s=fresh();
    CHECK(!xbox_PaceTake(&s,true,B(1),k(40,0))); // first display
    xbox_PaceSubmitted(&s,B(1),k(40,0),k(40,0));
    CHECK(!xbox_PaceTake(&s,true,B(2),k(41,0))); // fresh tick but wrong CRT
    xbox_PaceObserve(&s,k(42,1));CHECK(s.slot[1].owner==XBOX_PACE_SHOWN);
    CHECK(!xbox_PaceTake(&s,true,B(2),k(42,1))); // single consumption even on fallback
    xbox_PaceSubmitted(&s,B(2),k(43,1),k(43,1));
    CHECK(xbox_PaceTake(&s,true,B(0),k(44,2))); // preceding FIFO generation certified
    CHECK(!xbox_PaceTake(&s,true,B(0),k(44,2)));
    xbox_PaceSubmitted(&s,B(0),k(44,2),k(44,2));
    CHECK(!xbox_PaceTake(&s,false,B(1),k(45,0))); // generic clear never credits
    xbox_PaceSubmitted(&s,B(1),k(45,0),k(45,0));
    CHECK(xbox_PaceTake(&s,true,B(2),k(46,1))); // same address four generations later
    s=fresh();xbox_PaceSubmitted(&s,B(1),k(40,0),k(40,0));
    CHECK(!xbox_PaceTake(&s,true,B(2),k(40,1))); // ISR address w/o newer DPC tick
    s=fresh();xbox_PaceSubmitted(&s,B(1),k(40,0),k(40,0));
    CHECK(!xbox_PaceTake(&s,true,B(1),k(41,1)) && !s.valid); // active target or wrong SDK rotation
    s=fresh();xbox_PaceSubmitted(&s,B(1),k(40,0),k(40,0));
    XboxPaceScan torn=k(41,1);torn.stable=false;CHECK(!xbox_PaceTake(&s,true,B(2),torn));
    s=fresh();xbox_PaceSubmitted(&s,B(1),k(40,0),k(40,0));
    XboxPaceScan alien=k(41,1);alien.address+=4;CHECK(!xbox_PaceTake(&s,true,B(2),alien) && !s.valid);
    s=fresh();xbox_PaceSubmitted(&s,B(1),k(40,0),k(40,0));
    CHECK(!xbox_PaceTake(&s,true,B(2),k(39,1)));
    s=fresh();xbox_PaceSubmitted(&s,B(1),k(UINT32_MAX-1,0),k(UINT32_MAX,0));
    CHECK(!xbox_PaceTake(&s,true,B(2),k(0,1))); // countdown wrap conservatively refuses
    s=fresh();xbox_PaceSubmitted(&s,B(1),k(40,0),k(39,0));
    CHECK(!xbox_PaceTake(&s,true,B(2),k(43,1))); // enqueue window went backward
    s=fresh();s.sequence=UINT32_MAX;xbox_PaceSubmitted(&s,B(1),k(40,0),k(41,0));CHECK(!s.valid);
    s=fresh();xbox_PaceObserve(&s,k(41,2));CHECK(!s.valid); // foreign unqueued surface in valid range
    s=fresh();xbox_PaceSubmitted(&s,B(1),k(40,0),k(40,0));
    xbox_PaceObserve(&s,k(41,1));xbox_PaceObserve(&s,k(42,0));
    CHECK(!s.valid); // certified-retired buffer cannot reappear before enqueue
    s=fresh();xbox_PaceSubmitted(&s,B(1),k(40,0),k(40,0));
    // Three delayed entries, then same bus reused without ever seeing #1.
    xbox_PaceSubmitted(&s,B(2),k(41,0),k(41,0));
    xbox_PaceSubmitted(&s,B(0),k(42,0),k(42,0));
    xbox_PaceSubmitted(&s,B(1),k(43,0),k(43,0));
    CHECK(s.slot[1].owner==XBOX_PACE_UNCERTAIN);
    CHECK(!xbox_PaceTake(&s,true,B(2),k(44,1))); // could be earlier #1, never credit ABA
    // Uncertain #1 cannot spontaneously certify even after multiple ticks.
    xbox_PaceObserve(&s,k(45,1));CHECK(s.slot[1].owner==XBOX_PACE_UNCERTAIN);
    s=fresh();torn=k(40,0);torn.stable=false;
    xbox_PaceSubmitted(&s,B(1),torn,k(40,0));
    CHECK(s.slot[1].owner==XBOX_PACE_UNCERTAIN);
    xbox_PaceSubmitted(&s,B(2),k(41,1),k(41,1));
    CHECK(xbox_PaceTake(&s,true,B(0),k(42,2)) && s.slot[1].owner==XBOX_PACE_RETIRED);
    // Newer *unambiguous* slot #2 physically scanned; FIFO retired #1's old use.
    xbox_PaceSubmitted(&s,B(0),k(42,2),k(42,2));
    CHECK(xbox_PaceTake(&s,true,B(1),k(43,0)));
    uint32_t bad[]={0,3,0x00004000,0x03e00000,0x03ffb000,0xffffff00};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;++i){
        XboxPaceScan f={3,bad[i],true};
        xbox_PaceInit(&s,640,480,2560,f,0);CHECK(!s.valid && !xbox_PaceTake(&s,true,0,f));
    }
    xbox_PaceInit(&s,1280,960,5120,k(40,0),B(1));CHECK(!s.valid);
    xbox_PaceInit(&s,640,480,3072,k(40,0),B(1));CHECK(!s.valid);
    xbox_PaceInit(&s,640,480,2560,torn,B(1));CHECK(!s.valid);
}
// Independent FIFO oracle: queue stores monotonically increasing generations,
// not addresses or driver state. Verify every granted input names exactly the
// *most recently submitted generation*, not an older alias, and target isn't
// scanned or pending. Include unobserved retirements, queue-full retries,
// torn snapshots, wraps, generic clears and immediate repeated begins.
typedef struct Scenario {
    XboxPaceState s;unsigned produced,front,n,group,covered;uint32_t tick;unsigned queue[3];
} Scenario;
static uint64_t schedules,grants,retries;
static void blank(Scenario *a){
    ++a->tick;
    if(a->n){a->front=a->queue[0];for(unsigned i=1;i<a->n;++i)a->queue[i-1]=a->queue[i];--a->n;}
}
static XboxPaceScan scan(const Scenario *a,bool stable){
    XboxPaceScan p=k(a->tick,(int)(a->front%3));p.stable=stable;return p;
}
static void branches(Scenario a,unsigned depth){
    if(!depth){++schedules;return;}
    for(unsigned choice=0;choice<4;++choice){
        Scenario b=a;
        // Between entries, an IRQ may do nothing, select one, or complete two.
        unsigned nblank=choice==0?0:choice==3?2:1;
        for(unsigned i=0;i<nblank;++i)blank(&b);
        const unsigned next=(b.produced+1)%3; bool generic=(choice==2),torn=(choice==3);
        bool credit=xbox_PaceTake(&b.s,!generic,B(next),scan(&b,!torn));
        if(credit){
            ++grants;CHECK(b.produced && b.front==b.produced && !b.n && b.front%3!=next && !generic && !torn);
        }else{
            // Future event occurred, but a late GPU may not have marked its
            // head ready in time for the ISR. The DPC counter still advances.
            if(choice==0)++b.tick;else blank(&b);
            xbox_PaceObserve(&b.s,scan(&b,true));
        }
        // An extra IRQ before enqueue may be missed by the cooperative render owner.
        if(choice==1)blank(&b);
        XboxPaceScan before=scan(&b,choice!=3);
        while(b.n==3){++retries;blank(&b);} // unsuccessful pb_finished creates no generation
        unsigned id=++b.produced;b.queue[b.n++]=id;
        if(choice==2)blank(&b); // possible ISR before successful function returns
        xbox_PaceSubmitted(&b.s,B(next),before,scan(&b,true));
        branches(b,depth-1);
    }
}
int main(void){
    deterministic();Scenario s={0};s.s=fresh();s.tick=40;branches(s,8);
    s=(Scenario){0};s.s=fresh();s.tick=UINT32_MAX-4;branches(s,7);
    CHECK(grants>0 && retries>0 && schedules==81920);
    printf("PASS %lu explicit/oracle checks, %llu scheduling histories, %llu positive credits, %llu full retries\n",
        checks,(unsigned long long)schedules,(unsigned long long)grants,(unsigned long long)retries);
    return 0;
}
