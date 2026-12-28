/* Linux versions of the macOS system functions the game uses. */
#define _GNU_SOURCE
#include "macho.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <errno.h>
#include <pthread.h>
#include <math.h>
#include <time.h>
#include <wchar.h>
#include <wctype.h>
#include <ctype.h>
#include <locale.h>
#include <langinfo.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <dlfcn.h>
#include <fnmatch.h>
#include <malloc.h>
#include <sched.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/random.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/syscall.h>
#include <linux/futex.h>

void tl_missing_call(const char *n, void *ra){
    static const char *seen[4096]; static int ns; for(int i=0;i<ns;i++) if(seen[i]==n) return; if(ns<4096) seen[ns++]=n;
    long o=0; const char *w=macho_name(ra,&o); tl_logf("CALLED missing %s from %s+%ld\n",n,w?w:"?",o);
}
static locale_t cloc(void){ static locale_t c; if(!c) c=newlocale(LC_ALL_MASK,"C",0); return c; }
#define LL(l) ((l)?(l):cloc())  /* no locale means the standard one on macOS */
/* ---- variable arguments: Apple's va_list is a plain pointer to 8-byte slots ---- */
static inline void mkva(va_list *a, void *p){ struct { void *st,*gr,*vr; int go,vo; } *v=(void*)a; v->st=p; v->gr=v->vr=p; v->go=v->vo=0; }
#define VAL(p) va_list a; mkva(&a,p)
extern const char *tl_path(const char*,char*,size_t);
#define P(x) ({ static __thread char pb_[4200]; tl_path(x,pb_,sizeof pb_); })
/* ---- error numbers ---- */
static const unsigned char l2d[]={[EAGAIN]=35,[EDEADLK]=11,[ENAMETOOLONG]=63,[ENOLCK]=77,[ENOSYS]=78,[ENOTEMPTY]=66,[ELOOP]=62,[EOVERFLOW]=84,[EILSEQ]=92,[ENOTSOCK]=38,[EDESTADDRREQ]=39,[EMSGSIZE]=40,[EPROTOTYPE]=41,[ENOPROTOOPT]=42,[EPROTONOSUPPORT]=43,[EOPNOTSUPP]=102,[EAFNOSUPPORT]=47,[EADDRINUSE]=48,[EADDRNOTAVAIL]=49,[ENETDOWN]=50,[ENETUNREACH]=51,[ENETRESET]=52,[ECONNABORTED]=53,[ECONNRESET]=54,[ENOBUFS]=55,[EISCONN]=56,[ENOTCONN]=57,[ETIMEDOUT]=60,[ECONNREFUSED]=61,[EHOSTDOWN]=64,[EHOSTUNREACH]=65,[EALREADY]=37,[EINPROGRESS]=36,[ESTALE]=70,[EDQUOT]=69,[ECANCELED]=89};
int tl_l2d(int e){ return e>0&&e<(int)sizeof l2d&&l2d[e]?l2d[e]:e; }
static int d2l(int e){ if(e<11||(e>11&&e<35)) return e; for(unsigned i=0;i<sizeof l2d;i++) if(l2d[i]==e) return i; return e; }
static __thread int derr;
static int *s_error(void){ if(errno){ derr=tl_l2d(errno); errno=0; } return &derr; }
static char *s_strerror(int e){ return strerror(d2l(e)); }
static int s_strerror_r(int e,char*b,size_t n){ char t[256]; char*r=strerror_r(d2l(e),t,sizeof t); snprintf(b,n,"%s",r); return 0; }
#define R(x) ({ int r_=(x); r_>0?tl_l2d(r_):r_; })
/* ---- FILE: programs compiled for macOS look inside it, so they get their own struct ---- */
typedef struct { unsigned char *p; int r,w; short flags,file; char pad[128]; FILE *f; } DF;
static DF f_in,f_out,f_err; static DF *p_in=&f_in,*p_out=&f_out,*p_err=&f_err;
static DF *wrapf(FILE *f){ if(!f) return 0; DF *d=calloc(1,sizeof *d); d->f=f; d->file=fileno(f); return d; }
#define F(x) (((DF*)(x))->f)
static DF *s_fopen(const char*p,const char*m){ FILE*f=fopen(P(p),m); if(getenv("TL2_FILES")) tl_logf("fopen %s %s -> %d\n",p,m,f!=0); return wrapf(f); }
static DF *s_fdopen(int fd,const char*m){ return wrapf(fdopen(fd,m)); }
static DF *s_fmemopen(void*b,size_t n,const char*m){ return wrapf(fmemopen(b,n,m)); }
static int s_fclose(DF*d){ int r=fclose(d->f); if(d!=p_in&&d!=p_out&&d!=p_err) free(d); return r; }
static size_t s_fread(void*b,size_t s,size_t n,DF*d){ return fread(b,s,n,d->f); }
static size_t s_fwrite(const void*b,size_t s,size_t n,DF*d){ return fwrite(b,s,n,d->f); }
static int s_fseek(DF*d,long o,int w){ return fseek(d->f,o,w); } static long s_ftell(DF*d){ return ftell(d->f); }
static int s_feof(DF*d){ return feof(d->f); } static int s_ferror(DF*d){ return ferror(d->f); } static int s_fflush(DF*d){ return fflush(d?d->f:0); }
static int s_fgetc(DF*d){ return fgetc(d->f); } static int s_srget(DF*d){ d->r=0; return fgetc(d->f); }
static char *s_fgets(char*b,int n,DF*d){ return fgets(b,n,d->f); } static int s_fputc(int c,DF*d){ return fputc(c,d->f); } static int s_fputs(const char*s,DF*d){ return fputs(s,d->f); }
static int s_fileno(DF*d){ return fileno(d->f); } static void s_setlinebuf(DF*d){ setlinebuf(d->f); } static void s_setbuf(DF*d,char*b){ setbuf(d->f,b); }
static int s_ungetc(int c,DF*d){ return ungetc(c,d->f); } static wint_t s_fputwc(wchar_t c,DF*d){ return fputwc(c,d->f); } static wint_t s_getwc(DF*d){ return getwc(d->f); } static wint_t s_ungetwc(wint_t c,DF*d){ return ungetwc(c,d->f); }
static int s_vfprintf(DF*d,const char*f,void*p){ VAL(p); return vfprintf(d->f,f,a); }
static int s_vsnprintf(char*b,size_t n,const char*f,void*p){ VAL(p); return vsnprintf(b,n,f,a); }
static int s_vsprintf(char*b,const char*f,void*p){ VAL(p); return vsprintf(b,f,a); }
static int s_vswprintf(wchar_t*b,size_t n,const wchar_t*f,void*p){ VAL(p); return vswprintf(b,n,f,a); }
int i_printf(const char*f,void*p){ VAL(p); return vprintf(f,a); }
int i_fprintf(DF*d,const char*f,void*p){ VAL(p); return vfprintf(d->f,f,a); }
int i_sprintf(char*b,const char*f,void*p){ VAL(p); return vsprintf(b,f,a); }
int i_snprintf(char*b,size_t n,const char*f,void*p){ VAL(p); return vsnprintf(b,n,f,a); }
int i_sprintf_chk(char*b,int fl,size_t n,const char*f,void*p){ VAL(p); return vsnprintf(b,n,f,a); }
int i_sscanf(const char*s,const char*f,void*p){ VAL(p); return vsscanf(s,f,a); }
int i_fscanf(DF*d,const char*f,void*p){ VAL(p); return vfscanf(d->f,f,a); }
int i_fwprintf(DF*d,const wchar_t*f,void*p){ VAL(p); return vfwprintf(d->f,f,a); }
int i_swprintf(wchar_t*b,size_t n,const wchar_t*f,void*p){ VAL(p); return vswprintf(b,n,f,a); }
int i_snprintf_l(char*b,size_t n,locale_t l,const char*f,void*p){ VAL(p); locale_t o=uselocale(LL(l)); int r=vsnprintf(b,n,f,a); uselocale(o); return r; }
int i_asprintf_l(char**b,locale_t l,const char*f,void*p){ VAL(p); locale_t o=uselocale(LL(l)); int r=vasprintf(b,f,a); uselocale(o); return r; }
int i_NSLog(void**s,void*p){ VAL(p); fprintf(stderr,"NSLog: "); vfprintf(stderr,(char*)s[2],a); fputc('\n',stderr); return 0; }
extern int v_printf(),v_fprintf(),v_sprintf(),v_snprintf(),v_sprintf_chk(),v_sscanf(),v_fscanf(),v_fwprintf(),v_swprintf(),v_snprintf_l(),v_asprintf_l(),v_open(),v_openat(),v_fcntl(),v_ioctl(),v_curl_easy_setopt(),v_NSLog(),v_SDL_Log(),v_SDL_LogError(),v_SDL_SetError(),v_SDL_snprintf(),v_SDL_sscanf();
extern int d_setjmp(),d_longjmp(),d_chkstk();
/* ---- files ---- */
static int oflags(int f){ int r=f&3; if(f&4)r|=O_NONBLOCK; if(f&8)r|=O_APPEND; if(f&0x200)r|=O_CREAT; if(f&0x400)r|=O_TRUNC; if(f&0x800)r|=O_EXCL; if(f&0x100)r|=O_NOFOLLOW; if(f&0x100000)r|=O_DIRECTORY; if(f&0x1000000)r|=O_CLOEXEC; return r; }
int i_open(const char*p,int f,long*a){ int r=open(P(p),oflags(f),(f&0x200)?(int)a[0]:0); if(getenv("TL2_FILES")) tl_logf("open %s %x -> %d\n",p,f,r); return r; }
int i_openat(int d,const char*p,int f,long*a){ return openat(d==-2?AT_FDCWD:d,p,oflags(f),(f&0x200)?(int)a[0]:0); }
int i_fcntl(int fd,int c,long*a){ switch(c){ case 1: case 2: return fcntl(fd,c,(int)a[0]); case 3:{ int l=fcntl(fd,F_GETFL); if(l<0) return l; int r=l&3; if(l&O_NONBLOCK) r|=4; if(l&O_APPEND) r|=8; return r; } case 4: return fcntl(fd,F_SETFL,oflags((int)a[0])); case 51: return fsync(fd); default: return 0; } }
int i_ioctl(int fd,unsigned long c,long*a){ c&=0xffffffff; if(c==0x8004667e) return ioctl(fd,FIONBIO,(void*)a[0]); if(c==0x4004667f) return ioctl(fd,FIONREAD,(void*)a[0]); errno=ENOTTY; return -1; }
struct dstat { int32_t dev; uint16_t mode,nlink; uint64_t ino; uint32_t uid,gid; int32_t rdev,pad; struct timespec at,mt,ct,bt; int64_t size,blocks; int32_t blksize; uint32_t flags,gen; int32_t sp; int64_t q[2]; };
static int cvst(int r,struct stat*s,struct dstat*d){ if(r) return r; memset(d,0,sizeof *d); d->dev=s->st_dev; d->mode=s->st_mode; d->nlink=s->st_nlink; d->ino=s->st_ino; d->uid=s->st_uid; d->gid=s->st_gid; d->at=s->st_atim; d->mt=s->st_mtim; d->ct=d->bt=s->st_ctim; d->size=s->st_size; d->blocks=s->st_blocks; d->blksize=s->st_blksize; return 0; }
static int s_stat(const char*p,struct dstat*d){ struct stat s; int r=cvst(stat(P(p),&s),&s,d); if(getenv("TL2_FILES")) tl_logf("stat %s -> %d\n",p,r); return r; }
static int s_lstat(const char*p,struct dstat*d){ struct stat s; return cvst(lstat(P(p),&s),&s,d); }
static int s_fstat(int f,struct dstat*d){ struct stat s; return cvst(fstat(f,&s),&s,d); }
struct ddirent { uint64_t ino,seek; uint16_t reclen,namlen; uint8_t type; char name[1024]; };
/* The game lists the same folders over and over to correct upper/lower case, so lists are kept until the folder changes. */
typedef struct { char *path; dev_t dev; ino_t ino; struct timespec mt; int n,cap,refs,keep; struct { uint64_t ino; uint8_t type; char *name; } *e; } DL;
typedef struct { DL *l; int i; struct ddirent e; } DD;
static DL *dls[256]; static int dln; static pthread_mutex_t dlk=PTHREAD_MUTEX_INITIALIZER;
static void dl_free(DL*l){ if(--l->refs>0) return; for(int i=0;i<l->n;i++) free(l->e[i].name); free(l->e); free(l->path); free(l); }
static DL *dl_read(DIR*d,const char*p,struct stat*st){ DL*l=calloc(1,sizeof *l); l->refs=1; l->path=strdup(p); if(st){ l->dev=st->st_dev; l->ino=st->st_ino; l->mt=st->st_mtim; } struct dirent*e; while((e=readdir(d))){ if(l->n==l->cap){ l->cap=l->cap?l->cap*2:32; l->e=realloc(l->e,l->cap*sizeof *l->e); } l->e[l->n].ino=e->d_ino; l->e[l->n].type=e->d_type; l->e[l->n++].name=strdup(e->d_name); } closedir(d); return l; }
static DD *dd_new(DL*l){ DD*x=calloc(1,sizeof *x); x->l=l; return x; }
static DD *s_opendir(const char*p0){ char pb[4200]; const char*p=tl_path(p0,pb,sizeof pb); struct stat st; if(getenv("TL2_FILES")) tl_logf("opendir %s\n",p); if(stat(p,&st)) return 0;
    pthread_mutex_lock(&dlk); for(int i=0;i<dln;i++) if(!strcmp(dls[i]->path,p)){ DL*l=dls[i]; if(l->dev==st.st_dev&&l->ino==st.st_ino&&l->mt.tv_sec==st.st_mtim.tv_sec&&l->mt.tv_nsec==st.st_mtim.tv_nsec){ l->refs++; pthread_mutex_unlock(&dlk); return dd_new(l); } dls[i]=dls[--dln]; dl_free(l); break; } pthread_mutex_unlock(&dlk);
    DIR*d=opendir(p); if(!d) return 0; DL*l=dl_read(d,p,&st); struct timespec now; clock_gettime(CLOCK_REALTIME,&now);
    if(now.tv_sec-st.st_mtim.tv_sec>2){ /* a folder changed this moment may change again within the same clock tick */ pthread_mutex_lock(&dlk); if(dln==256){ dl_free(dls[0]); dls[0]=dls[--dln]; } l->refs++; dls[dln++]=l; pthread_mutex_unlock(&dlk); }
    return dd_new(l); }
static DD *s_fdopendir(int f){ DIR*d=fdopendir(f); return d?dd_new(dl_read(d,"",0)):0; }
static struct ddirent *s_readdir(DD*x){ if(x->i>=x->l->n) return 0; typeof(x->l->e) e=&x->l->e[x->i++]; x->e.ino=e->ino; x->e.type=e->type; x->e.namlen=strlen(e->name); x->e.reclen=(21+x->e.namlen+1+7)&~7; strcpy(x->e.name,e->name); return &x->e; }
static int s_readdir_r(DD*x,struct ddirent*o,struct ddirent**r){ struct ddirent*e=s_readdir(x); if(e){ memcpy(o,e,offsetof(struct ddirent,name)+e->namlen+1); *r=o; } else *r=0; return 0; }
static int s_closedir(DD*x){ pthread_mutex_lock(&dlk); dl_free(x->l); pthread_mutex_unlock(&dlk); free(x); return 0; }
static void *s_mmap(void*a,size_t n,int p,int f,int fd,off_t o){ int l=f&3; if(f&0x10) l|=MAP_FIXED; if(f&0x1000) l|=MAP_ANONYMOUS; return mmap(a,n,p,l,(f&0x1000)?-1:fd,o); }
static int s_fnmatch(const char*p,const char*s,int f){ int l=0; if(f&1)l|=FNM_NOESCAPE; if(f&2)l|=FNM_PATHNAME; if(f&4)l|=FNM_PERIOD; if(f&8)l|=FNM_LEADING_DIR; if(f&16)l|=FNM_CASEFOLD; return fnmatch(p,s,l); }
/* ---- time and system facts ---- */
static clockid_t ck(int c){ return c==0?CLOCK_REALTIME:c==12?CLOCK_PROCESS_CPUTIME_ID:c==16?CLOCK_THREAD_CPUTIME_ID:CLOCK_MONOTONIC; }
static int s_clock_gettime(int c,struct timespec*t){ return clock_gettime(ck(c),t); }
static uint64_t s_clock_ns(int c){ struct timespec t; clock_gettime(ck(c),&t); return t.tv_sec*1000000000ull+t.tv_nsec; }
static uint64_t s_mach_absolute_time(void){ return s_clock_ns(8); }
static int s_timebase(uint32_t*t){ t[0]=t[1]=1; return 0; }
static unsigned long s_clock(void){ return clock(); }
static long s_sysconf(int n){ switch(n){ case 29: return 16384; case 57: return sysconf(_SC_NPROCESSORS_CONF); case 58: return sysconf(_SC_NPROCESSORS_ONLN); case 200: return sysconf(_SC_PHYS_PAGES)*(sysconf(_SC_PAGESIZE)/4096)/4; case 5: return sysconf(_SC_OPEN_MAX); case 71: return sysconf(_SC_GETPW_R_SIZE_MAX); default: tl_logf("sysconf %d?\n",n); return -1; } }
static int s_sysctlbyname(const char*n,void*o,size_t*l,void*nw,size_t nl){ int64_t v=-1; const char*s=0;
    if(strstr(n,"cpu")&&!strstr(n,"brand")&&!strstr(n,"freq")&&!strstr(n,"family")) v=sysconf(_SC_NPROCESSORS_ONLN); else if(!strcmp(n,"hw.memsize")) v=(int64_t)sysconf(_SC_PHYS_PAGES)*sysconf(_SC_PAGESIZE);
    else if(!strcmp(n,"machdep.cpu.brand_string")) s="Apple M1"; else if(!strcmp(n,"hw.model")) s="MacBookPro17,1"; else if(!strcmp(n,"kern.osrelease")) s="24.0.0"; else if(!strcmp(n,"kern.osproductversion")) s="15.0"; else if(!strcmp(n,"sysctl.proc_translated")) v=0;
    tl_logf("sysctl %s\n",n);
    if(s){ size_t k=strlen(s)+1; if(o){ if(*l<k){ errno=ENOMEM; return -1; } memcpy(o,s,k); } if(l)*l=k; return 0; }
    if(v<0){ errno=ENOENT; return -1; } if(o&&l){ if(*l>=8){ *(int64_t*)o=v; *l=8; } else { *(int32_t*)o=v; *l=4; } } else if(l) *l=8; return 0; }
static int s_sysctl(int*m,unsigned n,void*o,size_t*l,void*nw,size_t nl){ tl_logf("sysctl {%d,%d}\n",m[0],n>1?m[1]:-1); if(m[0]==6){ int64_t v=-1; if(m[1]==3||m[1]==25) v=sysconf(_SC_NPROCESSORS_ONLN); if(m[1]==24) v=(int64_t)sysconf(_SC_PHYS_PAGES)*sysconf(_SC_PAGESIZE); if(m[1]==7) v=16384; if(v>=0&&o&&l){ if(*l>=8) *(int64_t*)o=v; else *(int*)o=v; return 0; } } errno=ENOENT; return -1; }
static int s_task_info(int t,int fl,int*o,unsigned*c){ memset(o,0,*c*4ul); return 5; }
static void s_arc4random_buf(void*b,size_t n){ uint8_t*p=b; while(n){ ssize_t r=getrandom(p,n>256?256:n,0); if(r>0){ p+=r; n-=r; } } }
static uint32_t s_arc4random(void){ uint32_t v; s_arc4random_buf(&v,4); return v; }
static char s_progname[]="Torchlight2";
/* ---- threads: Apple's objects start with a signature and can be statically initialised ---- */
#define MAGIC 0x544c324d55544558ull
typedef struct { uint64_t sig; union { pthread_mutex_t m; pthread_rwlock_t r; pthread_cond_t *c; pthread_attr_t *a; struct { int type; } t; } u; } DP;
static pthread_mutex_t initlock=PTHREAD_MUTEX_INITIALIZER;
static void mk(DP*d,int type){ pthread_mutexattr_t a; pthread_mutexattr_init(&a); pthread_mutexattr_settype(&a,type==2?PTHREAD_MUTEX_RECURSIVE:type==1?PTHREAD_MUTEX_ERRORCHECK:PTHREAD_MUTEX_NORMAL); pthread_mutex_init(&d->u.m,&a); __atomic_store_n(&d->sig,MAGIC,__ATOMIC_RELEASE); }
static inline pthread_mutex_t *M(DP*d){ uint64_t s=__atomic_load_n(&d->sig,__ATOMIC_ACQUIRE); if(s!=MAGIC){ pthread_mutex_lock(&initlock); if(d->sig!=MAGIC){ uint32_t g=d->sig; mk(d,g==0x32AAABA2?2:g==0x32AAABA1?1:0); } pthread_mutex_unlock(&initlock); } return &d->u.m; }
static int m_init(DP*d,DP*a){ mk(d,a?a->u.t.type:0); return 0; } static int m_destroy(DP*d){ if(d->sig==MAGIC) pthread_mutex_destroy(&d->u.m); d->sig=0x32AAABA7; return 0; }
static int m_lock(DP*d){ return R(pthread_mutex_lock(M(d))); } static int m_try(DP*d){ return R(pthread_mutex_trylock(M(d))); } static int m_unlock(DP*d){ return R(pthread_mutex_unlock(M(d))); }
static int ma_init(DP*a){ a->sig=1; a->u.t.type=0; return 0; } static int ma_destroy(DP*a){ return 0; } static int ma_settype(DP*a,int t){ a->u.t.type=t; return 0; }
static pthread_cond_t *C(DP*d){ if(__atomic_load_n(&d->sig,__ATOMIC_ACQUIRE)!=MAGIC){ pthread_mutex_lock(&initlock); if(d->sig!=MAGIC){ d->u.c=malloc(sizeof(pthread_cond_t)); pthread_cond_init(d->u.c,0); __atomic_store_n(&d->sig,MAGIC,__ATOMIC_RELEASE); } pthread_mutex_unlock(&initlock); } return d->u.c; }
static int c_init(DP*d,void*a){ d->sig=0; C(d); return 0; } static int c_destroy(DP*d){ if(d->sig==MAGIC){ pthread_cond_destroy(d->u.c); free(d->u.c); } d->sig=0x3CB0B1BB; return 0; }
static int c_signal(DP*d){ return pthread_cond_signal(C(d)); } static int c_broadcast(DP*d){ return pthread_cond_broadcast(C(d)); } static int c_wait(DP*d,DP*m){ return R(pthread_cond_wait(C(d),M(m))); }
static int c_timed(DP*d,DP*m,const struct timespec*t){ return R(pthread_cond_timedwait(C(d),M(m),t)); }
static int c_timedrel(DP*d,DP*m,const struct timespec*r){ struct timespec t; clock_gettime(CLOCK_REALTIME,&t); t.tv_sec+=r->tv_sec; t.tv_nsec+=r->tv_nsec; if(t.tv_nsec>=1000000000){ t.tv_nsec-=1000000000; t.tv_sec++; } return R(pthread_cond_timedwait(C(d),M(m),&t)); }
static pthread_rwlock_t *RW(DP*d){ if(__atomic_load_n(&d->sig,__ATOMIC_ACQUIRE)!=MAGIC){ pthread_mutex_lock(&initlock); if(d->sig!=MAGIC){ pthread_rwlock_init(&d->u.r,0); __atomic_store_n(&d->sig,MAGIC,__ATOMIC_RELEASE); } pthread_mutex_unlock(&initlock); } return &d->u.r; }
static int rw_rd(DP*d){ return pthread_rwlock_rdlock(RW(d)); } static int rw_wr(DP*d){ return pthread_rwlock_wrlock(RW(d)); } static int rw_un(DP*d){ return pthread_rwlock_unlock(RW(d)); }
static int a_init(DP*d){ d->u.a=malloc(sizeof(pthread_attr_t)); d->sig=MAGIC; return pthread_attr_init(d->u.a); } static int a_destroy(DP*d){ pthread_attr_destroy(d->u.a); free(d->u.a); return 0; }
static int a_stack(DP*d,size_t n){ return pthread_attr_setstacksize(d->u.a,n<262144?262144:n); } static int a_ok(DP*d,int v){ return 0; } static int a_getsp(DP*d,int*p){ p[0]=31; return 0; }
static int a_detach(DP*d,int s){ return pthread_attr_setdetachstate(d->u.a,s==2); }
static int t_create(pthread_t*t,DP*a,void*(*f)(void*),void*x){ return R(pthread_create(t,a?a->u.a:0,f,x)); }
static int t_once(uint64_t*o,void(*f)(void)){ static pthread_mutex_t l=PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP; if(__atomic_load_n(o,__ATOMIC_ACQUIRE)!=MAGIC){ pthread_mutex_lock(&l); if(*o!=MAGIC){ f(); __atomic_store_n(o,MAGIC,__ATOMIC_RELEASE); } pthread_mutex_unlock(&l); } return 0; }
static int k_create(unsigned long*k,void(*d)(void*)){ pthread_key_t x; int r=pthread_key_create(&x,d); *k=x+1; return R(r); } static int k_delete(unsigned long k){ return pthread_key_delete(k-1); }
static void *k_get(unsigned long k){ return pthread_getspecific(k-1); } static int k_set(unsigned long k,const void*v){ return pthread_setspecific(k-1,v); }
static int t_setname(const char*n){ char b[16]; snprintf(b,16,"%s",n); return pthread_setname_np(pthread_self(),b); } static int zero(void){ return 0; } static int one(void){ return 1; } static int minus1(void){ errno=ENOSYS; return -1; }
static unsigned t_mach(pthread_t t){ return (unsigned)(uintptr_t)t|1; }
static int u_wait(uint32_t op,void*a,uint64_t v,uint32_t us){ struct timespec t={us/1000000,us%1000000*1000}; long r=syscall(SYS_futex,a,FUTEX_WAIT_PRIVATE,(uint32_t)v,us?&t:0,0,0); return r<0?-1:0; }
static int u_wake(uint32_t op,void*a,uint64_t v){ syscall(SYS_futex,a,FUTEX_WAKE_PRIVATE,(op&0x100)?0x7fffffff:1,0,0,0); return 0; }
/* ---- characters and languages ---- */
static struct { char magic[8],enc[32]; void *f1,*f2; int32_t inv; uint32_t type[256]; int32_t lower[256],upper[256]; } __attribute__((packed)) runes;
static uint32_t cmask(int c){ uint32_t m=0; if(c<0||c>0x10ffff) return 0; if(iswalpha(c))m|=0x100; if(iswcntrl(c))m|=0x200; if(iswdigit(c))m|=0x400|(c<128?c-'0':0); if(iswgraph(c))m|=0x800; if(iswlower(c))m|=0x1000; if(iswpunct(c))m|=0x2000; if(iswspace(c))m|=0x4000; if(iswupper(c))m|=0x8000; if(iswxdigit(c))m|=0x10000; if(iswblank(c))m|=0x20000; if(iswprint(c))m|=0x40000; return m; }
static uint32_t s_maskrune(int c,unsigned long f){ return ((c>=0&&c<256)?runes.type[c]:cmask(c))&f; } static uint32_t s_maskrune_l(int c,unsigned long f,void*l){ return s_maskrune(c,f); }
static int s_tolower(int c){ return towlower(c); } static int s_toupper(int c){ return towupper(c); } static int s_tolower_l(int c,void*l){ return towlower(c); } static int s_toupper_l(int c,void*l){ return towupper(c); }
static const int lcmap[]={LC_ALL,LC_COLLATE,LC_CTYPE,LC_MONETARY,LC_NUMERIC,LC_TIME,LC_MESSAGES};
static char *s_setlocale(int c,const char*l){ int k=lcmap[c<0||c>6?0:c]; char*r=setlocale(k,l); if(!r&&l&&strstr(l,"UTF-8")) r=setlocale(k,"C.UTF-8"); return r; }
static locale_t s_newlocale(int m,const char*n,locale_t b){ int l=0; static const int k[]={LC_COLLATE_MASK,LC_CTYPE_MASK,LC_MESSAGES_MASK,LC_MONETARY_MASK,LC_NUMERIC_MASK,LC_TIME_MASK}; for(int i=0;i<6;i++) if(m&(1<<i)) l|=k[i]; return newlocale(l,n,b); }
#define LC(l) locale_t o_=uselocale(LL(l))
#define LR(t,x) ({ t r_=(x); uselocale(o_); r_; })
static struct lconv *s_localeconv_l(locale_t l){ LC(l); return LR(struct lconv*,localeconv()); } static int s_mbmax(locale_t l){ LC(l); return LR(int,(int)MB_CUR_MAX); }
static wint_t s_btowc_l(int c,locale_t l){ LC(l); return LR(wint_t,btowc(c)); } static int s_wctob_l(wint_t c,locale_t l){ LC(l); return LR(int,wctob(c)); }
static size_t s_mbrlen_l(const char*s,size_t n,mbstate_t*p,locale_t l){ LC(l); return LR(size_t,mbrlen(s,n,p)); } static size_t s_mbrtowc_l(wchar_t*w,const char*s,size_t n,mbstate_t*p,locale_t l){ LC(l); return LR(size_t,mbrtowc(w,s,n,p)); }
static size_t s_mbsnrtowcs_l(wchar_t*w,const char**s,size_t n,size_t k,mbstate_t*p,locale_t l){ LC(l); return LR(size_t,mbsnrtowcs(w,s,n,k,p)); } static size_t s_mbsrtowcs_l(wchar_t*w,const char**s,size_t n,mbstate_t*p,locale_t l){ LC(l); return LR(size_t,mbsrtowcs(w,s,n,p)); }
static int s_mbtowc_l(wchar_t*w,const char*s,size_t n,locale_t l){ LC(l); return LR(int,mbtowc(w,s,n)); } static size_t s_wcrtomb_l(char*s,wchar_t w,mbstate_t*p,locale_t l){ LC(l); return LR(size_t,wcrtomb(s,w,p)); } static size_t s_wcsnrtombs_l(char*d,const wchar_t**s,size_t n,size_t k,mbstate_t*p,locale_t l){ LC(l); return LR(size_t,wcsnrtombs(d,s,n,k,p)); }
static double s_strtold(const char*s,char**e){ return strtod(s,e); } static double s_strtold_l(const char*s,char**e,locale_t l){ return strtod_l(s,e,LL(l)); } static double s_wcstold(const wchar_t*s,wchar_t**e){ return wcstod(s,e); }
static int l_coll(const char*a,const char*b,locale_t l){ return strcoll_l(a,b,LL(l)); } static size_t l_xfrm(char*a,const char*b,size_t n,locale_t l){ return strxfrm_l(a,b,n,LL(l)); } static size_t l_ftime(char*a,size_t n,const char*f,const struct tm*t,locale_t l){ return strftime_l(a,n,f,t,LL(l)); }
static double l_tod(const char*s,char**e,locale_t l){ return strtod_l(s,e,LL(l)); } static float l_tof(const char*s,char**e,locale_t l){ return strtof_l(s,e,LL(l)); } static int l_wcoll(const wchar_t*a,const wchar_t*b,locale_t l){ return wcscoll_l(a,b,LL(l)); } static size_t l_wxfrm(wchar_t*a,const wchar_t*b,size_t n,locale_t l){ return wcsxfrm_l(a,b,n,LL(l)); }
static void l_free(locale_t l){ if(l&&l!=cloc()) freelocale(l); }
static char *s_nl_langinfo(int i){ static const nl_item k[]={[0]=CODESET,[1]=D_T_FMT,[2]=D_FMT,[3]=T_FMT}; return nl_langinfo(i>=0&&i<4?k[i]:CODESET); }
/* ---- small things ---- */
typedef struct { double s,c; } SC; typedef struct { float s,c; } SCF;
static SC s_sincos(double x){ SC r; sincos(x,&r.s,&r.c); return r; } static SCF s_sincosf(float x){ SCF r; sincosf(x,&r.s,&r.c); return r; }
static void *s_memcpy_chk(void*d,const void*s,size_t n,size_t m){ return memcpy(d,s,n); } static char *s_strcpy_chk(char*d,const char*s,size_t m){ return strcpy(d,s); }
static void s_mset16(void*d,const void*p,size_t n){ uint8_t*o=d; while(n>=16){ memcpy(o,p,16); o+=16; n-=16; } memcpy(o,p,n); }
static void s_assert(const char*f,const char*file,int l,const char*e){ fprintf(stderr,"assertion failed: %s (%s:%d %s)\n",e,file,l,f); abort(); }
static int s_atexit(void(*f)(void*),void*a,void*d){ return 0; } /* the process ends without running destructors */
static void s_bzero(void*p,size_t n){ memset(p,0,n); } static size_t s_malloc_size(void*p){ return p?malloc_usable_size(p):0; }
static int s_exit_(int r){ extern int tl_restart; fflush(0); if(tl_restart) r=42; _exit(r); }
static void s_barrier(void){ __sync_synchronize(); }
static __int128 s_divti3(__int128 a,__int128 b){ return a/b; } static unsigned __int128 s_udivti3(unsigned __int128 a,unsigned __int128 b){ return a/b; }
extern void *gl_lookup(const char*); static char glh[8];
static void *s_dlopen(const char*p,int m){ if(p&&strstr(p,"OpenGL")) return glh; tl_logf("dlopen %s\n",p?p:"(self)"); if(!p) return g_img[0]; Image*i=macho_load(p); if(i) macho_init(i,0,0,0); return i; }
static void *s_dlsym(void*h,const char*n){ extern void *tl_test_load(void); if(!strcmp(n,"tl2_test_load")) return tl_test_load(); if(h==glh) return gl_lookup(n); char b[512]; snprintf(b,sizeof b,"_%s",n); void*r=0; if((intptr_t)h>0) r=macho_sym(h,b); if(!r) for(int i=0;i<g_nimg&&!r;i++) r=macho_sym(g_img[i],b); if(!r) r=shim_lookup("",b); tl_logf("dlsym %s -> %d\n",n,r!=0); return r; }
static const char *s_dlerror(void){ return "not available on Linux"; }
struct ddl { const char *f; void *b; const char *s; void *a; };
static int s_dladdr(void*p,struct ddl*o){ Image*i=macho_find(p); if(!i) return 0; long k; o->f=i->path; o->b=i->base; o->s=macho_name(p,&k); o->a=(char*)p-k; return 1; }
struct uw { void *mh; void *dw; uintptr_t dwl; void *cu; uintptr_t cul; };
static int s_find_unwind(void*a,struct uw*u){ Image*im=macho_find(a); if(!im) return 0; memset(u,0,sizeof *u); u->mh=im->base; for(int i=0;i<im->nsects;i++){ if(!strcmp(im->sects[i].sect,"__eh_frame")){ u->dw=(void*)im->sects[i].addr; u->dwl=im->sects[i].size; } if(!strcmp(im->sects[i].sect,"__unwind_info")){ u->cu=(void*)im->sects[i].addr; u->cul=im->sects[i].size; } } return 1; }
static uintptr_t s_guard=0x5bd1e995a7c3f100ull; static void s_guardfail(void){ fprintf(stderr,"stack damaged, called from %s\n",macho_name(__builtin_return_address(0),0)); abort(); }
/* SHA-256 */
static uint8_t *s_sha256(const uint8_t*d,uint32_t n,uint8_t*o){ static const uint32_t K[64]={0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t h[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}; uint64_t L=((uint64_t)n+9+63)/64; 
    for(uint64_t k=0;k<L;k++){ uint8_t b[64]; for(int i=0;i<64;i++){ uint64_t p=k*64+i; b[i]=p<n?d[p]:p==n?0x80:0; } if(k==L-1) for(int i=0;i<8;i++) b[56+i]=((uint64_t)n*8)>>(56-8*i); uint32_t w[64],a[8];
        #define RR(x,c) (((x)>>(c))|((x)<<(32-(c))))
        for(int i=0;i<16;i++) w[i]=b[i*4]<<24|b[i*4+1]<<16|b[i*4+2]<<8|b[i*4+3]; for(int i=16;i<64;i++) w[i]=w[i-16]+w[i-7]+(RR(w[i-15],7)^RR(w[i-15],18)^(w[i-15]>>3))+(RR(w[i-2],17)^RR(w[i-2],19)^(w[i-2]>>10));
        memcpy(a,h,32); for(int i=0;i<64;i++){ uint32_t t1=a[7]+(RR(a[4],6)^RR(a[4],11)^RR(a[4],25))+((a[4]&a[5])^(~a[4]&a[6]))+K[i]+w[i],t2=(RR(a[0],2)^RR(a[0],13)^RR(a[0],22))+((a[0]&a[1])^(a[0]&a[2])^(a[1]&a[2])); memmove(a+1,a,28); a[4]+=t1; a[0]=t1+t2; } for(int i=0;i<8;i++) h[i]+=a[i]; }
    for(int i=0;i<8;i++){ o[i*4]=h[i]>>24; o[i*4+1]=h[i]>>16; o[i*4+2]=h[i]>>8; o[i*4+3]=h[i]; } return o; }

static int s_access(const char*p,int m){ return access(P(p),m); } static int s_chdir(const char*p){ return chdir(P(p)); } static int s_unlink(const char*p){ return unlink(P(p)); } static int s_remove(const char*p){ return remove(P(p)); } static int s_rmdir(const char*p){ return rmdir(P(p)); } static int s_mkdir(const char*p,mode_t m){ return mkdir(P(p),m); }
static int s_rename(const char*a,const char*b){ return rename(P(a),P(b)); } /* macOS has 4-byte microseconds; the 4 bytes after them are not cleared */
#define TV(n,t,o) for(int i_=0;(t)&&i_<n;i_++){ (o)[i_].tv_sec=(t)[i_].tv_sec; (o)[i_].tv_usec=*(const int32_t*)&(t)[i_].tv_usec; }
static int s_utimes(const char*p,const struct timeval*t){ struct timeval o[2]; TV(2,t,o); return utimes(P(p),t?o:0); } static int s_futimes(int f,const struct timeval*t){ struct timeval o[2]; TV(2,t,o); return futimes(f,t?o:0); }
static int s_select(int n,fd_set*r,fd_set*w,fd_set*e,const struct timeval*t){ struct timeval o[1]; TV(1,t,o); return select(n,r,w,e,t?o:0); }
extern int kq_new(),kq_event();
typedef struct { const char *n; void *p; } Ent;
#define S(n,f) {"_" #n,(void*)f}
#define N(n) {"_" #n,(void*)n}
static const Ent tab[]={
 S(CC_SHA256,s_sha256),S(OSMemoryBarrier,s_barrier),{"__DefaultRuneLocale",&runes},{"___assert_rtn",s_assert},{"___chkstk_darwin",d_chkstk},{"___cxa_atexit",s_atexit},{"___error",s_error},{"___exp10",exp10},{"___exp10f",exp10f},{"___maskrune",s_maskrune},{"___maskrune_l",s_maskrune_l},{"___memcpy_chk",s_memcpy_chk},{"___sincos_stret",s_sincos},{"___sincosf_stret",s_sincosf},{"___sprintf_chk",v_sprintf_chk},{"___srget",s_srget},{"___stack_chk_fail",s_guardfail},{"___stack_chk_guard",&s_guard},{"___stderrp",&p_err},{"___stdinp",&p_in},{"___stdoutp",&p_out},{"___strcpy_chk",s_strcpy_chk},{"___tolower",s_tolower},{"___toupper",s_toupper},{"____tolower_l",s_tolower_l},{"____toupper_l",s_toupper_l},{"____mb_cur_max_l",s_mbmax},
 {"___divti3",s_divti3},{"___udivti3",s_udivti3},{"___ulock_wait",u_wait},{"___ulock_wake",u_wake},{"__dyld_find_unwind_sections",s_find_unwind},{"__dyld_register_func_for_remove_image",zero},{"_mach_task_self_",&s_guard},{"__tlv_bootstrap",zero},{"___progname",s_progname},
 S(kill,zero),N(dup),N(dup2),S(setvbuf,zero),{"___darwin_check_fd_set_overflow",one},S(setenv,setenv),N(rindex),
 N(abort),S(access,s_access),N(acos),N(acosf),S(arc4random_buf,s_arc4random_buf),S(arc4random,s_arc4random),N(asin),N(asinf),N(atan),N(atan2),N(atan2f),N(atanf),N(atof),N(atoi),N(atoll),N(bsearch),S(bzero,s_bzero),N(calloc),S(chdir,s_chdir),S(clock,s_clock),S(clock_gettime,s_clock_gettime),S(clock_gettime_nsec_np,s_clock_ns),S(mach_absolute_time,s_mach_absolute_time),S(mach_timebase_info,s_timebase),N(close),S(closedir,s_closedir),N(cos),N(cosf),N(cosh),N(div),S(dlclose,zero),S(dlerror,s_dlerror),S(dlopen,s_dlopen),S(dlsym,s_dlsym),S(dladdr,s_dladdr),S(exit,s_exit_),S(_exit,s_exit_),N(exp),N(exp2),N(exp2f),N(expf),N(fabs),
 S(fclose,s_fclose),S(fcntl,v_fcntl),S(fdopen,s_fdopen),S(feof,s_feof),S(ferror,s_ferror),S(fflush,s_fflush),S(fgetc,s_fgetc),S(getc,s_fgetc),S(fgets,s_fgets),S(fileno,s_fileno),N(flock),S(fmemopen,s_fmemopen),N(fmod),N(fmodf),S(fnmatch,s_fnmatch),S(fopen,s_fopen),S(fprintf,v_fprintf),S(fputc,s_fputc),S(putc,s_fputc),S(fputs,s_fputs),S(fputwc,s_fputwc),S(getwc,s_getwc),S(ungetwc,s_ungetwc),S(ungetc,s_ungetc),S(fread,s_fread),N(free),N(frexp),N(frexpf),S(fscanf,v_fscanf),S(fseek,s_fseek),S(fseeko,s_fseek),S(fstat,s_fstat),N(fsync),S(ftell,s_ftell),S(ftello,s_ftell),S(futimes,s_futimes),S(fwprintf,v_fwprintf),S(fwrite,s_fwrite),N(getenv),N(gethostname),N(getpid),N(getppid),N(getrusage),N(gettimeofday),N(gmtime),N(gmtime_r),N(hypot),N(hypotf),S(ioctl,v_ioctl),N(isatty),S(kevent,kq_event),S(kqueue,kq_new),N(ldexp),N(ldexpf),N(localtime),N(localtime_r),N(log),N(log10),N(logf),N(log2),N(log2f),S(longjmp,d_longjmp),S(setjmp,d_setjmp),S(_setjmp,d_setjmp),S(_longjmp,d_longjmp),N(lseek),S(lstat,s_lstat),
 N(malloc),S(malloc_size,s_malloc_size),N(mbstowcs),N(memchr),N(memcmp),N(memcpy),N(memmove),N(memset),S(memset_pattern16,s_mset16),S(mkdir,s_mkdir),N(mkstemp),N(mktime),S(mmap,s_mmap),N(modf),N(modff),N(munmap),N(nanosleep),S(nl_langinfo,s_nl_langinfo),S(open,v_open),S(openat,v_openat),S(opendir,s_opendir),S(fdopendir,s_fdopendir),N(pipe),N(posix_memalign),N(aligned_alloc),N(pow),N(powf),S(printf,v_printf),
 S(pthread_attr_destroy,a_destroy),S(pthread_attr_getschedparam,a_getsp),S(pthread_attr_init,a_init),S(pthread_attr_setinheritsched,a_ok),S(pthread_attr_setschedparam,a_ok),S(pthread_attr_setschedpolicy,a_ok),S(pthread_attr_setdetachstate,a_detach),S(pthread_attr_setstacksize,a_stack),S(pthread_cond_broadcast,c_broadcast),S(pthread_cond_destroy,c_destroy),S(pthread_cond_init,c_init),S(pthread_cond_signal,c_signal),S(pthread_cond_timedwait,c_timed),S(pthread_cond_timedwait_relative_np,c_timedrel),S(pthread_cond_wait,c_wait),S(pthread_create,t_create),N(pthread_detach),N(pthread_join),N(pthread_self),S(pthread_getspecific,k_get),S(pthread_key_create,k_create),S(pthread_key_delete,k_delete),S(pthread_setspecific,k_set),S(pthread_mutex_destroy,m_destroy),S(pthread_mutex_init,m_init),S(pthread_mutex_lock,m_lock),S(pthread_mutex_trylock,m_try),S(pthread_mutex_unlock,m_unlock),S(pthread_mutexattr_destroy,ma_destroy),S(pthread_mutexattr_init,ma_init),S(pthread_mutexattr_settype,ma_settype),S(pthread_once,t_once),S(pthread_set_qos_class_self_np,zero),S(pthread_setname_np,t_setname),S(pthread_mach_thread_np,t_mach),S(pthread_rwlock_rdlock,rw_rd),S(pthread_rwlock_wrlock,rw_wr),S(pthread_rwlock_unlock,rw_un),S(sched_get_priority_max,zero),S(sched_get_priority_min,zero),N(sched_yield),
 S(putchar,putchar),N(puts),N(qsort),N(rand),N(srand),N(read),N(readlink),S(readdir,s_readdir),S(readdir_r,s_readdir_r),N(realloc),{"_realpath$DARWIN_EXTSN",realpath},N(realpath),S(remove,s_remove),S(rename,s_rename),S(rmdir,s_rmdir),N(scalbn),S(select,s_select),S(setlinebuf,s_setlinebuf),S(setbuf,s_setbuf),S(setlocale,s_setlocale),N(sin),N(sinf),N(sinh),N(sleep),S(snprintf,v_snprintf),S(sprintf,v_sprintf),S(sscanf,v_sscanf),S(stat,s_stat),
 N(strcasecmp),N(strcat),{"_strchr",(void*)(char*(*)(const char*,int))strchr},N(strcmp),N(strcpy),N(strcspn),N(strdup),S(strerror,s_strerror),S(strerror_r,s_strerror_r),N(strftime),N(strlen),N(strncasecmp),N(strncat),N(strncmp),N(strncpy),N(strpbrk),N(strrchr),N(strspn),N(strstr),N(strtod),N(strtof),N(strtok),N(strtol),N(strtoll),N(strtoul),N(strtoull),S(strtold,s_strtold),N(swab),S(swprintf,v_swprintf),S(sysconf,s_sysconf),S(sysctl,s_sysctl),S(sysctlbyname,s_sysctlbyname),N(system),N(tan),N(tanf),N(tanh),S(task_info,s_task_info),N(time),N(times),S(unlink,s_unlink),N(usleep),S(utimes,s_utimes),S(vfprintf,s_vfprintf),S(vsnprintf,s_vsnprintf),S(vsprintf,s_vsprintf),S(vswprintf,s_vswprintf),
 N(wcscasecmp),N(wcschr),N(wcscmp),N(wcscpy),N(wcsdup),N(wcslen),N(wcsncasecmp),N(wcsncpy),N(wcsrchr),N(wcsrtombs),N(wcstod),N(wcstof),S(wcstold,s_wcstold),N(wcstol),N(wcstoll),N(wcstoul),N(wcstoull),N(wcstombs),N(wmemchr),N(wmemcmp),N(wmemcpy),N(wmemmove),N(wmemset),N(write),N(getcwd),N(truncate),N(ftruncate),N(symlink),N(link),N(fchmod),
 S(asprintf_l,v_asprintf_l),S(snprintf_l,v_snprintf_l),S(btowc_l,s_btowc_l),S(wctob_l,s_wctob_l),S(freelocale,l_free),S(newlocale,s_newlocale),S(localeconv_l,s_localeconv_l),S(mbrlen_l,s_mbrlen_l),S(mbrtowc_l,s_mbrtowc_l),S(mbsnrtowcs_l,s_mbsnrtowcs_l),S(mbsrtowcs_l,s_mbsrtowcs_l),S(mbtowc_l,s_mbtowc_l),S(wcrtomb_l,s_wcrtomb_l),S(wcsnrtombs_l,s_wcsnrtombs_l),S(strcoll_l,l_coll),S(strftime_l,l_ftime),S(strtod_l,l_tod),S(strtof_l,l_tof),S(strtold_l,s_strtold_l),S(strxfrm_l,l_xfrm),S(wcscoll_l,l_wcoll),S(wcsxfrm_l,l_wxfrm),
 S(NSLog,v_NSLog),{0,0}};
extern void *apple_lookup(const char *n); extern void *media_lookup(const char *lib,const char *n);
void shims_start(void){ f_in.f=stdin; f_out.f=stdout; f_err.f=stderr; f_out.file=1; f_err.file=2; memcpy(runes.magic,"RuneMagA",8); strcpy(runes.enc,"NONE"); for(int i=0;i<256;i++){ runes.type[i]=i<128?cmask(i):0; runes.lower[i]=i<128?tolower(i):i; runes.upper[i]=i<128?toupper(i):i; } }
static int cmpent(const void*a,const void*b){ return strcmp(((Ent*)a)->n,((Ent*)b)->n); }
void *shim_lookup(const char*lib,const char*n){ static Ent *so; static int c; if(!so){ c=sizeof tab/sizeof *tab-1; so=malloc(c*sizeof *so); memcpy(so,tab,c*sizeof *so); qsort(so,c,sizeof *so,cmpent); }
    Ent k={n,0},*r=bsearch(&k,so,c,sizeof k,cmpent); if(r) return r->p; void*p=apple_lookup(n); return p?p:media_lookup(lib,n); }
