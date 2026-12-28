/* Keeps large drawing surfaces the game deletes, and hands them out again when it asks for the same size. The game keeps
   using its own number for the new surface; alias[] says which stored one stands behind it. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
extern void *gl_raw(const char*);
#define F(n) (f_##n?f_##n:(f_##n=(typeof(f_##n))gl_raw(#n)))
static void (*f_glBindTexture)(int,unsigned),(*f_glDeleteTextures)(int,const unsigned*),(*f_glTexImage2D)(int,int,int,int,int,int,int,int,const void*),(*f_glGetIntegerv)(int,int*),(*f_glGetTexParameteriv)(int,int,int*),(*f_glTexParameteri)(int,int,int),(*f_glActiveTexture)(int),(*f_glClearTexImage)(unsigned,int,int,int,const void*),(*f_glFramebufferTexture2D)(int,int,int,unsigned,int),
 (*f_glBindRenderbuffer)(int,unsigned),(*f_glDeleteRenderbuffers)(int,const unsigned*),(*f_glRenderbufferStorage)(int,int,int,int),(*f_glRenderbufferStorageMultisample)(int,int,int,int,int),(*f_glFramebufferRenderbuffer)(int,int,int,unsigned);
enum { REC=1024, LIM=384<<20 };
typedef struct { unsigned id; int fmt,w,h,ms; uint8_t rt,pooled; double t; } Rec;      /* a real surface */
typedef struct { unsigned from,to; } Al; typedef struct { Rec r[REC]; int n; Al a[256]; int na; size_t kept; uint32_t hit,miss; } Pool; static Pool T,R; static int off=-1;
static double now(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }
static int dis(void){ if(off<0) off=getenv("TL2_NOHOOKS")||getenv("TL2_NOPOOL"); return off; }
static unsigned real(Pool*p,unsigned id){ for(int i=0;i<p->na;i++) if(p->a[i].from==id) return p->a[i].to; return id; }
static Rec *rec(Pool*p,unsigned id){ for(int i=0;i<p->n;i++) if(p->r[i].id==id) return &p->r[i]; return 0; }
static size_t bytes(Rec*r){ return (size_t)r->w*r->h*4*(r->ms>1?r->ms:1); }
static void drop(Pool*p,Rec*r){ if(r->pooled) p->kept-=bytes(r); *r=p->r[--p->n]; }
static void kill1(Pool*p,Rec*r){ unsigned id=r->id; drop(p,r); if(p==&T) F(glDeleteTextures)(1,&id); else F(glDeleteRenderbuffers)(1,&id); }
static void trim(Pool*p){ double t=now(); for(;;){ Rec*o=0; for(int i=0;i<p->n;i++) if(p->r[i].pooled&&(!o||p->r[i].t<o->t)) o=&p->r[i]; if(!o||(p->kept<=LIM&&t-o->t<180)) return; kill1(p,o); } }
static Rec *take(Pool*p,int fmt,int w,int h,int ms){ for(int i=p->n-1;i>=0;i--){ Rec*r=&p->r[i]; if(r->pooled&&r->fmt==fmt&&r->w==w&&r->h==h&&r->ms==ms){ r->pooled=0; p->kept-=bytes(r); p->hit++; return r; } } p->miss++; return 0; }
static void note(Pool*p,unsigned id,int fmt,int w,int h,int ms){ Rec*r=rec(p,id); if(!r){ if(p->n==REC) return; r=&p->r[p->n++]; memset(r,0,sizeof *r); r->id=id; } r->fmt=fmt; r->w=w; r->h=h; r->ms=ms; r->rt=p==&R; }
static int big(int w,int h){ return w*(long)h>=256*256; }
static void w_bindtex(int t,unsigned id){ F(glBindTexture)(t,T.na?real(&T,id):id); }
static void w_teximage(int t,int l,int fmt,int w,int h,int b,int f,int ty,const void*d){
    if(dis()||t!=0xde1||(l==0&&(d||!big(w,h)))){ if(t==0xde1&&l==0&&T.n){ int c=0; F(glGetIntegerv)(0x8069,&c); Rec*r=rec(&T,c); if(r) drop(&T,r); } F(glTexImage2D)(t,l,fmt,w,h,b,f,ty,d); return; }
    int c=0; F(glGetIntegerv)(0x8069,&c); if(l>0){ Rec*r=T.n?rec(&T,c):0; if(r) r->ms=-1; /* has smaller versions: never kept */ F(glTexImage2D)(t,l,fmt,w,h,b,f,ty,d); return; }
    int isal=0; for(int i=0;i<T.na;i++) if(T.a[i].to==(unsigned)c) isal=1; Rec*r=(c&&!isal&&!rec(&T,c)&&T.na<256)?take(&T,fmt,w,h,0):0;
    if(r){ static const int P[]={0x2801,0x2800,0x2802,0x2803,0x813d,0x813c,0x884c,0x884d,0x8191}; int v[9]; for(int i=0;i<9;i++) F(glGetTexParameteriv)(t,P[i],&v[i]); r->rt=0; T.a[T.na].from=c; T.a[T.na++].to=r->id; F(glBindTexture)(t,r->id); for(int i=0;i<9;i++) F(glTexParameteri)(t,P[i],v[i]); if(F(glClearTexImage)) f_glClearTexImage(r->id,0,f,ty,0); return; }
    F(glTexImage2D)(t,l,fmt,w,h,b,f,ty,d); if(c) note(&T,c,fmt,w,h,0); }
static void w_fbtex(int a,int b,int c,unsigned id,int l){ unsigned x=T.na?real(&T,id):id; if(x&&T.n){ Rec*r=rec(&T,x); if(r) r->rt=1; } F(glFramebufferTexture2D)(a,b,c,x,l); }
static void unbind(unsigned id){ int act=0,c; F(glGetIntegerv)(0x84e0,&act); for(int u=0;u<16;u++){ F(glActiveTexture)(0x84c0+u); F(glGetIntegerv)(0x8069,&c); if((unsigned)c==id) F(glBindTexture)(0xde1,0); } F(glActiveTexture)(act); }
static void w_deltex(int n,const unsigned*ids){ for(int i=0;i<n;i++){ unsigned id=ids[i],x=id; if(!id) continue; for(int k=0;k<T.na;k++) if(T.a[k].from==id){ x=T.a[k].to; T.a[k]=T.a[--T.na]; F(glDeleteTextures)(1,&id); break; }
        Rec*r=T.n?rec(&T,x):0; if(r&&r->rt&&r->ms==0&&!dis()){ unbind(x); r->pooled=1; r->t=now(); T.kept+=bytes(r); trim(&T); } else { if(r) drop(&T,r); F(glDeleteTextures)(1,&x); } } }
static void w_bindrb(int t,unsigned id){ F(glBindRenderbuffer)(t,R.na?real(&R,id):id); }
static void rbs(int t,int ms,int fmt,int w,int h){ int c=0; if(!dis()&&big(w,h)){ F(glGetIntegerv)(0x8ca7,&c); int isal=0; for(int i=0;i<R.na;i++) if(R.a[i].to==(unsigned)c) isal=1; Rec*r=(c&&!isal&&!rec(&R,c)&&R.na<256)?take(&R,fmt,w,h,ms):0; if(r){ R.a[R.na].from=c; R.a[R.na++].to=r->id; F(glBindRenderbuffer)(t,r->id); return; } }
    if(ms) F(glRenderbufferStorageMultisample)(t,ms,fmt,w,h); else F(glRenderbufferStorage)(t,fmt,w,h); if(c) note(&R,c,fmt,w,h,ms); }
static void w_rbs(int t,int fmt,int w,int h){ rbs(t,0,fmt,w,h); } static void w_rbsm(int t,int ms,int fmt,int w,int h){ rbs(t,ms,fmt,w,h); }
static void w_fbrb(int a,int b,int c,unsigned id){ F(glFramebufferRenderbuffer)(a,b,c,R.na?real(&R,id):id); }
static void w_delrb(int n,const unsigned*ids){ for(int i=0;i<n;i++){ unsigned id=ids[i],x=id; if(!id) continue; for(int k=0;k<R.na;k++) if(R.a[k].from==id){ x=R.a[k].to; R.a[k]=R.a[--R.na]; F(glDeleteRenderbuffers)(1,&id); break; }
        Rec*r=R.n?rec(&R,x):0; int c=0; if(r&&!dis()){ F(glGetIntegerv)(0x8ca7,&c); if((unsigned)c==x) F(glBindRenderbuffer)(0x8d41,0); r->pooled=1; r->t=now(); R.kept+=bytes(r); trim(&R); } else F(glDeleteRenderbuffers)(1,&x); } }
static const struct { const char *n; void *p; } t[]={{"glBindTexture",w_bindtex},{"glTexImage2D",w_teximage},{"glDeleteTextures",w_deltex},{"glFramebufferTexture2D",w_fbtex},{"glBindRenderbuffer",w_bindrb},{"glRenderbufferStorage",w_rbs},{"glRenderbufferStorageMultisample",w_rbsm},{"glFramebufferRenderbuffer",w_fbrb},{"glDeleteRenderbuffers",w_delrb},{0,0}};
void *tl_pool_lookup(const char *n){ size_t l=strlen(n); for(int i=0;t[i].n;i++){ size_t k=strlen(t[i].n); if(!strncmp(n,t[i].n,k)&&(l==k||(l==k+3&&!strcmp(n+k,"EXT")))) return t[i].p; } return 0; }
void tl_pool_stats(char*b,size_t n){ snprintf(b,n,", surfaces reused %u, new %u, kept %zu MB",T.hit+R.hit,T.miss+R.miss,(T.kept+R.kept)>>20); }
