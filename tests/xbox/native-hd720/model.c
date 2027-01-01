// Independent synthetic queue observations; no SDK, emulator or title.
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "xbox/hd720_slots.h"
static const unsigned seq[]={0,1,1,0,0,1,1,0};
static unsigned checks;
#define CHECK(a) do{++checks;assert(a);}while(0)
int main(void){
 pb_present_ring_receipt r={.version=PB_PRESENT_RING_RECEIPT_VERSION,.running=1,.back=1,.vbl=0xfffffffe};
 for(int i=0;i<3;++i)r.fb_bus[i]=0x400000u+i*XHD_BYTES;r.scanout_bus=r.fb_bus[0];
 XboxHdSlots o={0};CHECK(xbox_HdInit(&o,&r));CHECK(o.pic[0]==1&&o.pic[1]==2);
 pb_present_ring_receipt z=r;z.fb_bus[1]+=4096;CHECK(!xbox_HdInit(&o,&z));
 z=r;z.scanout_bus+=64;CHECK(!xbox_HdInit(&o,&z));z=r;z.debug=1;CHECK(!xbox_HdInit(&o,&z));
 z=r;z.fb_bus[0]=0x3fff000u;CHECK(!xbox_HdInit(&o,&z));z=r;z.ready[1]=1;CHECK(!xbox_HdShape(&z));
 z=r;z.ready[0]=z.ready[1]=z.ready[2]=1;CHECK(xbox_HdShape(&z)&&!xbox_HdEmpty(&z)&&!xbox_HdInit(&o,&z));
 XboxHdWrite p;CHECK(xbox_HdPlan(&o,&r,0,0,&p)==XHD_BAD);CHECK(xbox_HdShowPlan(&o,&r,0)==XHD_BAD);
 unsigned slots[3][6]={{0}},oracle[2][6]={{0}},copies=0,whole_remaps=0,inplace=0,seen=0;
 for(unsigned t=0;t<8;++t){
  unsigned j=seq[t],full=(t==0||t==1||t==5||t==6);
  CHECK(xbox_HdPoll(&o,&r)==XHD_GO);
  if(t==4)CHECK(xbox_HdShowPlan(&o,&r,j)==2);
  CHECK(xbox_HdPlan(&o,&r,j,full,&p)==XHD_GO);XboxHdWrite invalid=p;invalid.dst=o.scan;
  CHECK(!xbox_HdBegin(&o,&r,&invalid));
  CHECK(xbox_HdBegin(&o,&r,&p));CHECK(!xbox_HdBegin(&o,&r,&p));
  invalid=p;invalid.copy^=1;CHECK(!xbox_HdEnd(&o,&invalid,true)&&o.writing);
  invalid=p;invalid.logical^=1;CHECK(!xbox_HdEnd(&o,&invalid,true)&&o.writing);
  invalid=p;invalid.whole^=1;CHECK(!xbox_HdEnd(&o,&invalid,true)&&o.writing);
  CHECK(p.dst!=o.scan&&p.dst!=o.pic[j^1]);CHECK(xbox_HdShowPlan(&o,&r,j)==XHD_BAD);
  if(p.copy){for(int i=0;i<6;++i)slots[p.dst][i]=slots[p.oldslot][i];++copies;}
  else if(p.dst!=p.oldslot){CHECK(full);++whole_remaps;}else ++inplace;
  if(full)for(int i=0;i<6;++i)oracle[j][i]=slots[p.dst][i]=t+1;
  else if(t!=4)oracle[j][t%6]=slots[p.dst][t%6]=t*100;
  CHECK(xbox_HdEnd(&o,&p,true));CHECK(!xbox_HdEnd(&o,&p,true));CHECK(!xbox_HdBegin(&o,&r,&p));
  for(int k=0;k<2;++k)if(o.valid[k])for(int i=0;i<6;++i)CHECK(slots[o.pic[k]][i]==oracle[k][i]);
  CHECK(xbox_HdShowPlan(&o,&r,j)==XHD_GO);CHECK(o.pend_slot==XHD_NONE);
  // A returned BUSY does not call Issued. Snapshot cannot self-create a ticket.
  CHECK(xbox_HdPoll(&o,&r)==XHD_GO&&o.pend_slot==XHD_NONE);
  CHECK(xbox_HdIssued(&o,&r,j));CHECK(!xbox_HdIssued(&o,&r,j));
  CHECK(xbox_HdPlan(&o,&r,j,1,&p)==XHD_WAIT);
  XboxHdSlots saved=o;z=r;z.debug=1;CHECK(xbox_HdPoll(&o,&z)==XHD_WAIT&&o.pend_slot==saved.pend_slot);
  z=r;z.fb_bus[2]+=16;CHECK(xbox_HdPoll(&o,&z)==XHD_BAD);
  unsigned q=r.published,slot=o.pic[j];seen|=1u<<slot;
  z=r;z.vbl+=19;CHECK(xbox_HdPoll(&o,&z)==XHD_WAIT); // elapsed without FIFO callback
  r.label[q]=slot;r.ready[q]=1;r.published=(q+1)%3;
  CHECK(xbox_HdPoll(&o,&r)==XHD_WAIT);z=r;z.label[q]=(slot+1)%3;CHECK(xbox_HdPoll(&o,&z)==XHD_BAD);
  r.scanout_bus=r.fb_bus[slot];CHECK(xbox_HdPoll(&o,&r)==XHD_WAIT); // IRQ picked, DPC pending
  r.ready[q]=0;r.retired=(q+1)%3;CHECK(xbox_HdPoll(&o,&r)==XHD_BAD); // no actual later VBL
  z=r;z.vbl++;z.scanout_bus=o.bus[o.scan];CHECK(xbox_HdPoll(&o,&z)==XHD_BAD);
  r.vbl++;CHECK(xbox_HdPoll(&o,&r)==XHD_GO&&o.pend_slot==XHD_NONE&&o.scan==slot);
 }
 CHECK(seen==7&&copies==2&&whole_remaps==1&&inplace==5);
 // Failed protected copy never changes either logical mapping; failed in-place
 // overwrite explicitly invalidates only its own logical pixels.
 unsigned current=seq[7];CHECK(xbox_HdPlan(&o,&r,current,0,&p)==XHD_GO&&p.copy);
 unsigned old=o.pic[current];CHECK(xbox_HdBegin(&o,&r,&p));CHECK(!xbox_HdEnd(&o,&p,false)&&!o.writing&&o.pic[current]==old&&o.valid[current]);
 unsigned other=current^1;CHECK(xbox_HdPlan(&o,&r,other,1,&p)==XHD_GO&&!p.copy);
 CHECK(xbox_HdBegin(&o,&r,&p));CHECK(!xbox_HdEnd(&o,&p,false)&&!o.valid[other]&&o.valid[current]);
 o.generation=UINT64_MAX;CHECK(xbox_HdPlan(&o,&r,current,1,&p)==XHD_BAD);CHECK(xbox_HdShowPlan(&o,&r,current)==XHD_BAD);
 printf("PASS: %u ownership assertions, 8 real-ring model generations, both original logical pictures retained, 2 partial native COW, 1 full remap, 5 in place; late IRQ, callback, VBL/ABA, debug/full/foreign/tampered ticket/failure cases. Model only.\n",checks);
}
