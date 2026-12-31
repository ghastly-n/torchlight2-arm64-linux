/* Decoded sounds are kept and copied afterwards. The game decodes a sound effect again each time something that uses it is made, and
   entering an area makes hundreds of them. The whole compressed sound is compared before a stored one is used.
   TL2_NOSOUNDS=1 decodes every time, as before (repeats are still counted). TL2_SOUNDCHECK=1 decodes anyway and compares. */
#include "macho.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
typedef struct { uint8_t *b,*e,*c; } Vec;                                   /* a C++ vector of bytes */
typedef struct { uint8_t pad0[0x10]; int channels,rate; uint8_t pad1[8]; int format,pad2; Vec pcm; uint64_t frames; int step; } Snd;
_Static_assert(__builtin_offsetof(Snd,format)==0x20&&__builtin_offsetof(Snd,pcm)==0x28&&__builtin_offsetof(Snd,frames)==0x40&&__builtin_offsetof(Snd,step)==0x48,"layout");
typedef struct { uint64_t h; uint32_t n,use; uint8_t *src,*pcm; size_t sz; int channels,rate,format,step; uint64_t frames; } Kept;
enum { SLOTS=8192 }; static Kept k[SLOTS]; static int nk; static size_t total; static uint32_t clk; static pthread_mutex_t mu=PTHREAD_MUTEX_INITIALIZER;
static size_t MOST=400u<<20;
#define BIGGEST (6u<<20)
static int (*o_dec)(const Vec*,Snd*); static void *(*cxx_new)(size_t);
static uint32_t calls,again,wrong; static double spent,copying; static int off=-1,chk;
extern void *shim_lookup(const char*,const char*);
static double now(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }
static uint64_t hash(const uint8_t *p,size_t n){ uint64_t h=0x9e3779b97f4a7c15ull^n,v; for(;n>=8;p+=8,n-=8){ memcpy(&v,p,8); h=(h^v)*0xff51afd7ed558ccdull; h^=h>>32; } v=0; memcpy(&v,p,n); h=(h^v)*0xc4ceb9fe1a85ec53ull; return h^h>>29; }
static void forget(int i){ free(k[i].src); free(k[i].pcm); total-=k[i].sz+k[i].n; k[i]=k[--nk]; }
static int h_dec(const Vec *in,Snd *s){ size_t n=in->e-in->b; double t=now(); if(off<0){ off=getenv("TL2_NOSOUNDS")!=0; if(getenv("TL2_SOUNDMB")) MOST=(size_t)atol(getenv("TL2_SOUNDMB"))<<20; chk=getenv("TL2_SOUNDCHECK")!=0; }
    if(!cxx_new||n<16||n>BIGGEST||s->pcm.b) return o_dec(in,s);
    uint64_t h=hash(in->b,n); int hit=0; Snd want; uint8_t *copy=0; pthread_mutex_lock(&mu); calls++;
    for(int i=0;i<nk;i++) if(k[i].h==h&&k[i].n==n&&!memcmp(k[i].src,in->b,n)){ Kept *q=&k[i]; q->use=++clk; again++; hit=1; if(off) break;
        copy=cxx_new(q->sz?q->sz:1); memcpy(copy,q->pcm,q->sz); want=*s; want.channels=q->channels; want.rate=q->rate; want.format=q->format; want.step=q->step; want.frames=q->frames; want.pcm=(Vec){copy,copy+q->sz,copy+q->sz}; break; }
    pthread_mutex_unlock(&mu);
    if(copy&&!chk){ *s=want; copying+=now()-t; return 0; }
    int r=o_dec(in,s); size_t sz=s->pcm.e-s->pcm.b; spent+=now()-t;
    if(copy){ if(r||sz!=(size_t)(want.pcm.e-want.pcm.b)||memcmp(copy,s->pcm.b,sz)||s->channels!=want.channels||s->rate!=want.rate||s->format!=want.format||s->step!=want.step||s->frames!=want.frames){ wrong++; fprintf(stderr,"sounds: a stored sound DIFFERS\n"); } return r; /* the test copy is left behind on purpose */ }
    if(r||hit||!sz||sz>BIGGEST) return r;
    uint8_t *a=malloc(n),*b=malloc(sz); if(!a||!b){ free(a); free(b); return r; } memcpy(a,in->b,n); memcpy(b,s->pcm.b,sz);
    pthread_mutex_lock(&mu); while(nk&&(nk==SLOTS||total+n+sz>MOST)){ int o=0; for(int i=1;i<nk;i++) if(k[i].use<k[o].use) o=i; forget(o); }
    k[nk++]=(Kept){h,(uint32_t)n,++clk,a,b,sz,s->channels,s->rate,s->format,s->step,s->frames}; total+=n+sz; pthread_mutex_unlock(&mu); return r; }
void sounds_stats(FILE *f){ if(calls) fprintf(f,"   sounds: %u asked for, %u of them again, decoding %.0f ms, copying %.0f ms, %d kept (%zu MB), %u wrong\n",calls,again,spent*1000,copying*1000,nk,total>>20,wrong); }
extern int tl_hook(void*,void*,void**);
void sounds_hook(Image *im){ if(strcmp(im->name,"Torchlight2")) return; Image *fm=0; for(int i=0;i<g_nimg;i++){ if(!strcmp(g_img[i]->name,"libfmodex.dylib")) fm=g_img[i]; if(!cxx_new) cxx_new=macho_sym(g_img[i],"__Znwm"); }
    if(!cxx_new) cxx_new=shim_lookup("libc++.1.dylib","__Znwm");
    void *f=0; if(fm) for(uint32_t i=0;i<fm->nall&&!f;i++) if(strstr(fm->all[i].name,"decodeToPcm16ERKNSt3__16vectorIhNS0_9allocatorIhEEEEPNS_9SoundImplE")) f=(void*)fm->all[i].addr; /* a private function: not among the exported names */
    static const uint32_t first[4]={0xa9bc5ff8,0xa90157f6,0xa9024ff4,0xa9037bfd};
    if(!f||!cxx_new||memcmp(f,first,16)||!tl_hook(f,h_dec,(void**)&o_dec)){ fprintf(stderr,"sounds: left as they are (library %d, function %d, memory %d)\n",fm!=0,f!=0,cxx_new!=0); return; } fprintf(stderr,"sounds: decoded ones are kept\n"); }
