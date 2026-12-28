/* Sockets: macOS numbers and address layout turned into Linux ones. */
#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/statvfs.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <netdb.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <errno.h>
#include <pthread.h>
typedef struct { uint8_t len,fam; uint8_t d[126]; } DA;
static int fam(int f){ return f==30?AF_INET6:f; } static int dfam(int f){ return f==AF_INET6?30:f; }
static socklen_t in_(const DA*a,socklen_t n,struct sockaddr_storage*s){ memset(s,0,sizeof *s); if(!a) return 0; if(n>sizeof *s) n=sizeof *s; memcpy(s,a,n); s->ss_family=fam(a->fam); return n; }
static void out_(struct sockaddr_storage*s,socklen_t n,DA*a,socklen_t*l){ if(!a||!l) return; socklen_t m=n<*l?n:*l; memcpy(a,s,m); if(m>1){ a->len=n; a->fam=dfam(s->ss_family); } *l=n; }
static int n_socket(int f,int t,int p){ return socket(fam(f),t,p); }
static int n_bind(int s,const DA*a,socklen_t n){ struct sockaddr_storage x; n=in_(a,n,&x); return bind(s,(void*)&x,n); } static int n_connect(int s,const DA*a,socklen_t n){ struct sockaddr_storage x; n=in_(a,n,&x); return connect(s,(void*)&x,n); }
static int n_accept(int s,DA*a,socklen_t*l){ struct sockaddr_storage x; socklen_t n=sizeof x; int r=accept(s,(void*)&x,&n); if(r>=0) out_(&x,n,a,l); return r; }
static int n_peer(int s,DA*a,socklen_t*l){ struct sockaddr_storage x; socklen_t n=sizeof x; int r=getpeername(s,(void*)&x,&n); if(!r) out_(&x,n,a,l); return r; } static int n_name(int s,DA*a,socklen_t*l){ struct sockaddr_storage x; socklen_t n=sizeof x; int r=getsockname(s,(void*)&x,&n); if(!r) out_(&x,n,a,l); return r; }
static int mf(int f){ int r=f&7; if(f&0x80) r|=MSG_DONTWAIT; if(f&0x40) r|=MSG_WAITALL; return r|MSG_NOSIGNAL; }
static ssize_t n_send(int s,const void*b,size_t n,int f){ return send(s,b,n,mf(f)); } static ssize_t n_recv(int s,void*b,size_t n,int f){ return recv(s,b,n,mf(f)); }
static ssize_t n_sendto(int s,const void*b,size_t n,int f,const DA*a,socklen_t l){ struct sockaddr_storage x; l=in_(a,l,&x); return sendto(s,b,n,mf(f),l?(void*)&x:0,l); }
static ssize_t n_recvfrom(int s,void*b,size_t n,int f,DA*a,socklen_t*l){ struct sockaddr_storage x; socklen_t k=sizeof x; ssize_t r=recvfrom(s,b,n,mf(f),(void*)&x,&k); if(r>=0) out_(&x,k,a,l); return r; }
struct dmsg { DA *name; uint32_t nlen; struct iovec *iov; int iovn; void *c; uint32_t cl; int fl; };
static ssize_t n_sendmsg(int s,const struct dmsg*m,int f){ struct sockaddr_storage x; struct msghdr h={0}; h.msg_namelen=in_(m->name,m->nlen,&x); h.msg_name=h.msg_namelen?&x:0; h.msg_iov=m->iov; h.msg_iovlen=m->iovn; return sendmsg(s,&h,mf(f)); }
static ssize_t n_recvmsg(int s,struct dmsg*m,int f){ struct sockaddr_storage x; struct msghdr h={0}; h.msg_name=&x; h.msg_namelen=sizeof x; h.msg_iov=m->iov; h.msg_iovlen=m->iovn; ssize_t r=recvmsg(s,&h,mf(f)); if(r>=0){ socklen_t l=m->nlen; out_(&x,h.msg_namelen,m->name,&l); m->nlen=l; m->cl=0; m->fl=h.msg_flags&MSG_TRUNC?0x10:0; } return r; }
static int opt(int*l,int*o){ if(*l==0xffff){ *l=SOL_SOCKET; switch(*o){ case 4: *o=SO_REUSEADDR; break; case 8: *o=SO_KEEPALIVE; break; case 0x20: *o=SO_BROADCAST; break; case 0x80: case 0x1080: *o=SO_LINGER; break; case 0x200: *o=SO_REUSEPORT; break; case 0x1001: *o=SO_SNDBUF; break; case 0x1002: *o=SO_RCVBUF; break; case 0x1005: *o=SO_SNDTIMEO; break; case 0x1006: *o=SO_RCVTIMEO; break; case 0x1007: *o=SO_ERROR; break; case 0x1008: *o=SO_TYPE; break; default: return 0; } }
    else if(*l==IPPROTO_IPV6){ if(*o==27) *o=IPV6_V6ONLY; } else if(*l==IPPROTO_IP){ switch(*o){ case 9: *o=IP_MULTICAST_IF; break; case 10: *o=IP_MULTICAST_TTL; break; case 11: *o=IP_MULTICAST_LOOP; break; case 12: *o=IP_ADD_MEMBERSHIP; break; case 13: *o=IP_DROP_MEMBERSHIP; break; case 4: *o=IP_TTL; break; case 3: *o=IP_TOS; break; } } return 1; }
extern int tl_l2d(int);
static int n_setopt(int s,int l,int o,const void*v,socklen_t n){ if(!opt(&l,&o)) return 0; if(l==SOL_SOCKET&&(o==SO_RCVTIMEO||o==SO_SNDTIMEO)&&n==16){ int64_t t[2]={*(int64_t*)v,((int32_t*)v)[2]}; return setsockopt(s,l,o,t,16); } return setsockopt(s,l,o,v,n); } static int n_getopt(int s,int l,int o,void*v,socklen_t*n){ if(!opt(&l,&o)){ errno=ENOPROTOOPT; return -1; } int r=getsockopt(s,l,o,v,n); if(!r&&l==SOL_SOCKET&&o==SO_ERROR) *(int*)v=tl_l2d(*(int*)v); return r; }
static const char *n_ntop(int f,const void*a,char*b,socklen_t n){ return inet_ntop(fam(f),a,b,n); } static int n_pton(int f,const char*s,void*d){ return inet_pton(fam(f),s,d); }
static struct hostent *n_ipnode(const char*n,int f,int fl,int*e){ struct hostent h,*r=0; char *b=malloc(8192); int he=0; gethostbyname2_r(n,fam(f),&h,b,8192,&r,&he); if(!r){ free(b); if(e)*e=he; return 0; } struct hostent *o=malloc(sizeof *o); *o=h; o->h_addrtype=dfam(o->h_addrtype); return o; }
static void n_freeh(struct hostent*h){ free(h); }
/* work the game asks to run on the main thread later */
static struct blk { void *isa; int fl,res; void (*f)(void*); } *q[256]; static int qn; static pthread_mutex_t ql=PTHREAD_MUTEX_INITIALIZER; long tl_mainq[32];
static void n_async(void*u,struct blk*b){ pthread_mutex_lock(&ql); int sz=((int*)*(void**)((char*)b+24))[2]; struct blk*c=malloc(sz<32?32:sz); memcpy(c,b,sz<32?32:sz); if(qn<256) q[qn++]=c; pthread_mutex_unlock(&ql); }
void tl_runq(void){ while(qn){ pthread_mutex_lock(&ql); struct blk*b=q[0]; memmove(q,q+1,--qn*8); pthread_mutex_unlock(&ql); b->f(b); } }
struct tm3 { int64_t v; int32_t s; uint32_t f; int64_t e; }; static double cmsec(struct tm3*t){ return t->s?(double)t->v/t->s:0; } static int cmcmp(struct tm3*a,struct tm3*b){ double x=cmsec(a),y=cmsec(b); return x<y?-1:x>y; }
static long nil(void){ return 0; } static int bad(void){ errno=ENOSYS; return -1; }
static struct { const char *n; void *p; } t[]={{"_socket",n_socket},{"_bind",n_bind},{"_connect",n_connect},{"_accept",n_accept},{"_listen",listen},{"_getpeername",n_peer},{"_getsockname",n_name},{"_send",n_send},{"_recv",n_recv},{"_sendto",n_sendto},{"_recvfrom",n_recvfrom},{"_sendmsg",n_sendmsg},{"_recvmsg",n_recvmsg},{"_setsockopt",n_setopt},{"_getsockopt",n_getopt},{"_shutdown",shutdown},{"_inet_ntop",n_ntop},{"_inet_pton",n_pton},{"_if_indextoname",if_indextoname},{"_if_nametoindex",if_nametoindex},{"_getservbyname",getservbyname},{"_getipnodebyname",n_ipnode},{"_freehostent",n_freeh},
 {"_dispatch_async",n_async},{"__dispatch_main_q",tl_mainq},{"__NSConcreteStackBlock",tl_mainq+8},{"__NSConcreteGlobalBlock",tl_mainq+16},{"_CMTimeCompare",cmcmp},{"_CMTimeGetSeconds",cmsec},
 {"_CFStringTokenizerCreate",nil},{"_CFStringTokenizerAdvanceToNextToken",nil},{"_CFStringTokenizerCopyBestStringLanguage",nil},{"_CFStringTokenizerGetCurrentTokenRange",nil},{"_CFStringGetHyphenationLocationBeforeIndex",bad},{"_CFStringCreateWithSubstring",nil},{"_CVPixelBufferLockBaseAddress",bad},{"_CVPixelBufferUnlockBaseAddress",nil},{"_CVPixelBufferRelease",nil},{"_CVPixelBufferGetBaseAddress",nil},{"_CVPixelBufferGetBytesPerRow",nil},{"_CVPixelBufferGetWidth",nil},{"_CVPixelBufferGetHeight",nil},
 {"dyld_stub_binder",nil},{"_copyfile_state_alloc",nil},{"_copyfile_state_free",nil},{"_fcopyfile",bad},{"_catclose",nil},{"_catgets",nil},{"_catopen",bad},{"_statvfs",bad},{"_fchmodat",bad},{"_unlinkat",bad},{"_utimensat",bad},{0,0}};
void *net_lookup(const char*n){ for(int i=0;t[i].n;i++) if(!strcmp(t[i].n,n)) return t[i].p; return 0; }
