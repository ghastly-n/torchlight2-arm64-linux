/* TL2_PROF=1: samples the main thread and names what ran in slow frames. */
#define _GNU_SOURCE
#include "macho.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <dlfcn.h>
#include <ucontext.h>
#include <sys/syscall.h>
#define N 4096
#define D 24
static struct { double t; int n; uintptr_t a[D]; } ring[N]; static volatile unsigned head; static int on=-1; static uintptr_t lo,hi; static timer_t tm;
static double now(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }
static void tick(int s, siginfo_t *si, void *u){ mcontext_t *m=&((ucontext_t*)u)->uc_mcontext; unsigned h=head%N; int n=0; ring[h].t=now(); ring[h].a[n++]=m->pc; ring[h].a[n++]=m->regs[30]&0xffffffffffffull; uintptr_t *fp=(void*)m->regs[29];
    while(n<D&&(uintptr_t)fp>=lo&&(uintptr_t)fp<hi-16&&!((uintptr_t)fp&7)){ uintptr_t r=fp[1]&0xffffffffffffull; if(r) ring[h].a[n++]=r; uintptr_t *x=(void*)fp[0]; if(x<=fp) break; fp=x; } ring[h].n=n; __atomic_store_n(&head,head+1,__ATOMIC_RELEASE); }
static void start(void){ on=getenv("TL2_PROF")&&atoi(getenv("TL2_PROF")); if(!on) return; pthread_attr_t a; void *b; size_t z; pthread_getattr_np(pthread_self(),&a); pthread_attr_getstack(&a,&b,&z); lo=(uintptr_t)b; hi=lo+z;
    struct sigaction sa={.sa_sigaction=tick,.sa_flags=SA_SIGINFO|SA_RESTART}; sigaction(SIGPROF,&sa,0); struct sigevent e={0}; e.sigev_notify=SIGEV_THREAD_ID; e.sigev_signo=SIGPROF; e._sigev_un._tid=syscall(SYS_gettid); if(timer_create(CLOCK_MONOTONIC,&e,&tm)){ on=0; return; } struct itimerspec i={{0,2000000},{0,2000000}}; timer_settime(tm,0,&i,0); fprintf(stderr,"profiler on\n"); }
static void name(uintptr_t p,char *o,size_t n){ const char *s=macho_name((void*)p,0); if(s){ snprintf(o,n,"%s",s+(s[0]=='_')); return; } Dl_info d; if(dladdr((void*)p,&d)&&d.dli_fname){ const char *f=strrchr(d.dli_fname,'/'); snprintf(o,n,"%s!%s",f?f+1:d.dli_fname,d.dli_sname?d.dli_sname:"?"); } else snprintf(o,n,"?"); }
struct ent { char k[200]; int c; }; static int ce(const void*a,const void*b){ return ((struct ent*)b)->c-((struct ent*)a)->c; }
static void add(struct ent *e,int *n,int max,const char *k){ for(int i=0;i<*n;i++) if(!strcmp(e[i].k,k)){ e[i].c++; return; } if(*n<max){ snprintf(e[*n].k,200,"%s",k); e[(*n)++].c=1; } }
/* called after each frame; wait = time spent handing the picture to the driver */
void tl_prof_frame(double t0,double t1,double wait){ if(on<0) start(); if(!on) return; static struct ent tot[600]; static int nt,ns,nm; static struct ent mod[64]; static double last; static unsigned from;
    unsigned h=__atomic_load_n(&head,__ATOMIC_ACQUIRE); if(h-from>N) from=h-N; double ms=(t1-t0)*1000; static struct ent leaf[200],path[200]; int nl=0,np=0,cnt=0;
    for(;from<h;from++){ typeof(ring[0]) *r=&ring[from%N]; if(r->t<t0||r->t>t1) continue; char k[200]; int g=-1; for(int i=0;i<r->n;i++) if(macho_find((void*)r->a[i])){ g=i; break; }
        cnt++; Dl_info d; const char *mn="?"; Image *im=macho_find((void*)r->a[0]); if(im) mn=im->name; else if(dladdr((void*)r->a[0],&d)&&d.dli_fname) mn=strrchr(d.dli_fname,'/')?strrchr(d.dli_fname,'/')+1:d.dli_fname; add(mod,&nm,64,mn); ns++;
        if(g>=0){ name(r->a[g],k,200); add(tot,&nt,600,k); }
        if(ms>40){ name(r->a[0],k,90); add(leaf,&nl,200,k); int seen=0; char ks[8][200]; for(int i=g<0?r->n:g;i<r->n;i++){ name(r->a[i],k,120); int dup=0; for(int j=0;j<seen&&j<8;j++) if(!strcmp(ks[j],k)) dup=1; if(dup) continue; if(seen<8) strcpy(ks[seen],k); seen++; add(path,&np,200,k); } } }
    if(ms>40){ qsort(leaf,nl,sizeof *leaf,ce); qsort(path,np,sizeof *path,ce); fprintf(stderr,"SLOW %.0f ms (display %.0f ms, %d samples)\n",ms,wait*1000,cnt); for(int i=0;i<6&&i<nl;i++) fprintf(stderr,"  at %d%% %s\n",leaf[i].c*100/(cnt?cnt:1),leaf[i].k); for(int i=0,s=0;i<np&&s<22;i++) if(path[i].c*100>=cnt*4){ fprintf(stderr,"  in %d%% %s\n",path[i].c*100/(cnt?cnt:1),path[i].k); s++; } }
    if(!last) last=t1; if(t1-last>30){ last=t1; qsort(tot,nt,sizeof *tot,ce); qsort(mod,nm,sizeof *mod,ce); fprintf(stderr,"PROFILE 30 s, %d samples\n",ns); for(int i=0;i<10&&i<nm;i++) fprintf(stderr,"  mod %.1f%% %s\n",mod[i].c*100./ns,mod[i].k); for(int i=0;i<30&&i<nt;i++) fprintf(stderr,"  fn %.1f%% %s\n",tot[i].c*100./ns,tot[i].k); nt=nm=ns=0; } }
