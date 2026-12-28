/* macOS kqueue/kevent for sockets and pipes, on top of Linux epoll. */
#define _GNU_SOURCE
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
typedef struct { uint64_t ident; int16_t filter; uint16_t flags; uint32_t fflags; int64_t data; void *udata; } KE;
enum { ADD=1, DEL=2, EN=4, DIS=8, ONESHOT=16, CLEAR=32, RECEIPT=64, ERR=0x4000, EOFF=0x8000 };
typedef struct { struct { uint8_t on,off,clear,once; void *u; } f[2]; } Reg;      /* 0 read, 1 write */
typedef struct Q { int fd; Reg *r; int n; KE pend[256]; int np; pthread_mutex_t m; } Q;
static Q *qs[32]; static pthread_mutex_t gl=PTHREAD_MUTEX_INITIALIZER; extern int tl_l2d(int);
static Q *get(int fd){ Q *q=0; pthread_mutex_lock(&gl); for(int i=0;i<32;i++) if(qs[i]&&qs[i]->fd==fd) q=qs[i]; pthread_mutex_unlock(&gl); return q; }
int kq_new(void){ int fd=epoll_create1(EPOLL_CLOEXEC); if(fd<0) return fd; Q *q=calloc(1,sizeof *q); q->fd=fd; pthread_mutex_init(&q->m,0); pthread_mutex_lock(&gl); int ok=0; for(int i=0;i<32;i++) if(qs[i]&&qs[i]->fd==fd) qs[i]=0; for(int i=0;i<32&&!ok;i++) if(!qs[i]){ qs[i]=q; ok=1; } pthread_mutex_unlock(&gl); if(!ok){ close(fd); free(q); errno=EMFILE; return -1; } return fd; }
static int apply(Q *q,int fd,int changed){ Reg *r=&q->r[fd]; struct epoll_event e={0}; e.data.fd=fd; for(int i=0;i<2;i++) if(r->f[i].on&&!r->f[i].off){ e.events|=i?EPOLLOUT:EPOLLIN|EPOLLRDHUP; if(r->f[i].clear) e.events|=EPOLLET; }
    if(!r->f[0].on&&!r->f[1].on){ epoll_ctl(q->fd,EPOLL_CTL_DEL,fd,0); return 0; }
    if(!epoll_ctl(q->fd,EPOLL_CTL_MOD,fd,&e)) return 0; if(errno!=ENOENT) return errno;
    /* the number belongs to a new file: forget what was registered for the old one */
    if(changed>=0){ memset(&r->f[!changed],0,sizeof r->f[0]); e.events=changed?EPOLLOUT:EPOLLIN|EPOLLRDHUP; if(r->f[changed].clear) e.events|=EPOLLET; }
    return epoll_ctl(q->fd,EPOLL_CTL_ADD,fd,&e)?errno:0; }
static int change(Q *q,const KE *k){ int i=k->filter==-1?0:k->filter==-2?1:-1; int fd=k->ident; if(i<0) return EINVAL; if(fd<0||fd>1<<20) return EBADF;
    if(fd>=q->n){ int n=fd+64; q->r=realloc(q->r,n*sizeof(Reg)); memset(q->r+q->n,0,(n-q->n)*sizeof(Reg)); q->n=n; } Reg *r=&q->r[fd];
    if(k->flags&DEL){ if(!r->f[i].on) return ENOENT; memset(&r->f[i],0,sizeof r->f[i]); apply(q,fd,-1); return 0; }
    if(k->flags&ADD){ r->f[i].on=1; r->f[i].off=0; r->f[i].clear=!!(k->flags&CLEAR); r->f[i].once=!!(k->flags&ONESHOT); r->f[i].u=k->udata; } else if(!r->f[i].on) return ENOENT;
    if(k->flags&DIS) r->f[i].off=1; if(k->flags&EN) r->f[i].off=0; int e=apply(q,fd,i); if(e) memset(&r->f[i],0,sizeof r->f[i]); return e; }
int kq_event(int kfd,const KE *ch,int nch,KE *ev,int nev,const struct timespec *ts){
    Q *q=get(kfd); if(!q){ errno=EBADF; return -1; } int out=0; pthread_mutex_lock(&q->m);
    for(int i=0;i<nch;i++){ KE k=ch[i]; int e=change(q,&k); if(e||(k.flags&RECEIPT)){ if(out<nev){ ev[out]=k; ev[out].flags=ERR; ev[out++].data=tl_l2d(e); } else if(e){ pthread_mutex_unlock(&q->m); errno=e; return -1; } } }
    while(q->np&&out<nev){ ev[out++]=q->pend[0]; memmove(q->pend,q->pend+1,--q->np*sizeof(KE)); } pthread_mutex_unlock(&q->m); if(out||nev<=0) return out;
    struct epoll_event e[128]; int64_t end=-1; struct timespec t; if(ts){ clock_gettime(CLOCK_MONOTONIC,&t); end=t.tv_sec*1000ll+t.tv_nsec/1000000+ts->tv_sec*1000ll+(ts->tv_nsec+999999)/1000000; }
    for(;;){ int ms=-1; if(ts){ clock_gettime(CLOCK_MONOTONIC,&t); int64_t l=end-(t.tv_sec*1000ll+t.tv_nsec/1000000); ms=l<0?0:l>1<<30?1<<30:l; }
        int n=epoll_wait(kfd,e,nev<128?nev:128,ms); if(n<0) return -1; if(!n) return 0; pthread_mutex_lock(&q->m);
        for(int j=0;j<n;j++){ int fd=e[j].data.fd,x=e[j].events; if(fd>=q->n) continue; Reg *r=&q->r[fd]; for(int i=0;i<2;i++){ if(!r->f[i].on||r->f[i].off) continue; int hit=x&(EPOLLERR|EPOLLHUP|(i?EPOLLOUT:EPOLLIN|EPOLLRDHUP)); if(!hit) continue;
                KE k={fd,i?-2:-1,ADD|(r->f[i].clear?CLEAR:0),0,0,r->f[i].u}; if(x&(EPOLLHUP|EPOLLERR|(i?0:EPOLLRDHUP))) k.flags|=EOFF; if(!i){ int a=0; ioctl(fd,FIONREAD,&a); k.data=a; } else k.data=65536;
                if(r->f[i].once){ memset(&r->f[i],0,sizeof r->f[i]); apply(q,fd,-1); }
                if(out<nev) ev[out++]=k; else if(q->np<256) q->pend[q->np++]=k; } }
        pthread_mutex_unlock(&q->m); if(out) return out; if(ts&&!ms) return 0; } }
