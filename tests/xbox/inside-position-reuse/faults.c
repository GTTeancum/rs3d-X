// Linux x86_64 only. Deliberate *synthetic* invalid values or guard access;
// use a child process so real unmasked signals do not terminate the suite.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "xbox/inside_position_reuse.h"
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct { int sig,code,rv;uintptr_t where,address;uint32_t mx;uint16_t sw; } Record;
static int wfd;
static void caught(int sig,siginfo_t*si,void*data){ucontext_t*uc=data;Record r={0};r.sig=sig;r.code=si->si_code;r.where=(uintptr_t)uc->uc_mcontext.gregs[REG_RIP];r.address=(uintptr_t)si->si_addr;if(uc->uc_mcontext.fpregs){r.mx=uc->uc_mcontext.fpregs->mxcsr;r.sw=uc->uc_mcontext.fpregs->swd;}(void)write(wfd,&r,sizeof r);_exit(0);}
static void run_child(unsigned arm,unsigned kind,ModernDraw*d,ModernVert*base,void*guard,size_t page){struct sigaction a={0};a.sa_sigaction=caught;a.sa_flags=SA_SIGINFO;sigemptyset(&a.sa_mask);sigaction(SIGFPE,&a,NULL);sigaction(SIGSEGV,&a,NULL);uint32_t n=0xfffe2112u,mx=0x1f80u;uint16_t cw=0x037fu;XboxInsidePositionRun run={0};D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX];ModernVert*v=base;
    float den=0x1p-120f;switch(kind){case 0:v[0].tl.sx=0x1.fffffep127f;d->pixel[0]=5.f;break;case 1:v[0].tl.sx=den;d->pixel[0]=den;break;case 2:v[0].tl.rhw=1.37f;break;case 3:v[0].tl.rhw=0;break;default:break;}
    __asm__ volatile("fninit; fldcw %0; ldmxcsr %1"::"m"(cw),"m"(mx):"memory");
    (void)xbox_InsidePositionForRun(&run,d,v,out,&n);       // warm identical geometry, then clear all sticky bits
    uint32_t f=kind==0?8u:kind==1?16u:kind==2?32u:kind==3?4u:0u;mx&=~(f<<7);cw=(uint16_t)(cw&~f);n=0xfffe2112u;
    if(kind>=4){size_t present=(kind-4)*sizeof(ModernVert)+4;v=(ModernVert*)((char*)guard+page-present);memcpy(v,base,present);}
    __asm__ volatile("fnclex; fldcw %0; ldmxcsr %1"::"m"(cw),"m"(mx):"memory");
    bool ok=arm?xbox_InsidePositionForRun(&run,d,v,out,&n):xbox_ModernClipTriangle(d,v,out,&n);Record r={0};r.rv=(int)ok;(void)write(wfd,&r,sizeof r);_exit(0);
}
int main(void){const size_t pg=(size_t)sysconf(_SC_PAGESIZE);void*g=mmap(NULL,2*pg,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(g==MAP_FAILED||mprotect((char*)g+pg,pg,PROT_NONE))return 2;unsigned fpe=0,segv=0,clean=0;for(unsigned kind=0;kind<7;kind++){Record rr[2];for(unsigned a=0;a<2;a++){int fd[2];if(pipe(fd))return 2;pid_t p=fork();if(p<0)return 2;if(!p){close(fd[0]);wfd=fd[1];ModernDraw d={0};d.clipSpace=1;d.pixel[0]=d.pixel[2]=1;ModernVert v[3]={0};for(unsigned i=0;i<3;i++){v[i].row=-1;v[i].tl.sx=.75f;v[i].tl.sy=.5f;v[i].tl.sz=.25f;v[i].tl.rhw=1.f;}run_child(a,kind,&d,v,g,pg);}close(fd[1]);ssize_t n=read(fd[0],rr+a,sizeof rr[a]);close(fd[0]);int st=0;waitpid(p,&st,0);if(n!=sizeof rr[a]||!WIFEXITED(st)||WEXITSTATUS(st))return 3;}
 Record*a=rr,*b=rr+1;int want=kind<3?SIGFPE:kind==3?0:SIGSEGV;if(a->sig!=want||a->sig!=b->sig||a->code!=b->code||a->rv!=b->rv||a->mx!=b->mx||a->sw!=b->sw||(want==SIGFPE&&a->where!=b->where)||(want==SIGSEGV&&a->address!=b->address)){fprintf(stderr,"FAIL fault case %u want %d got %d/%d code %d/%d rv %d/%d sameIP %d addr %#lx/%#lx mx %#x/%#x sw %#x/%#x\n",kind,want,a->sig,b->sig,a->code,b->code,a->rv,b->rv,a->where==b->where,(unsigned long)a->address,(unsigned long)b->address,a->mx,b->mx,a->sw,b->sw);return 1;}if(want==SIGFPE)fpe++;else if(want==SIGSEGV)segv++;else clean++;}
 munmap(g,2*pg);printf("PASS %u actual unmasked first faults at identical stock instruction, %u guard-page first addresses, %u nontrapping invalid case\n",fpe,segv,clean);return 0;}
