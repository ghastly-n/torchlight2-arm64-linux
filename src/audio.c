/* Apple's AudioUnit output, played through SDL. */
#define _GNU_SOURCE
#include "macho.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern void *media_lib(int); extern void *tl_str(const char*);
typedef struct { double rate; uint32_t fmt,flags,bpp,fpp,bpf,ch,bits,res; } ASBD;
typedef struct { int (*f)(void*,uint32_t*,void*,uint32_t,uint32_t,void*); void *ref; } RCB;
typedef struct { ASBD in; RCB cb; unsigned dev; uint64_t pos; float *tmp; } AU;
static AU au; static int frames=1024;
struct spec { int freq; uint16_t format; uint8_t ch,sil; uint16_t samples,pad; uint32_t size; void (*cb)(void*,uint8_t*,int); void *ud; };
struct abuf { uint32_t ch,n; void *p; }; struct abl { uint32_t n,pad; struct abuf b[8]; };
#define SDLF(r,n,a) ((r(*)a)dlsym(media_lib(0),#n))
/* TL2_SOUNDTRACE=file: writes what is played, with the time of each piece, for tests/videosync.py */
#include <time.h>
static void fill1(void*,uint8_t*,int);
static void fill(void *u,uint8_t *o,int n){ fill1(u,o,n); static FILE *f; static int t; if(!t){ t=1; if(getenv("TL2_SOUNDTRACE")) f=fopen(getenv("TL2_SOUNDTRACE"),"wb"); } if(f){ struct timespec x; clock_gettime(CLOCK_MONOTONIC,&x); double h[2]={x.tv_sec+x.tv_nsec/1e9,n/8}; fwrite(h,8,2,f); fwrite(o,1,n,f); fflush(f); } }
static void fill1(void *u,uint8_t *o,int n){ ASBD *a=&au.in; int fr=n/8; float *out=(void*)o; memset(o,0,n); if(!au.cb.f) return;
    int inter=!(a->flags&0x20), flt=a->flags&1, bs=a->bits/8; struct abl l={0}; if(!au.tmp) au.tmp=calloc(8*65536,4); 
    l.n=inter?1:a->ch; for(unsigned i=0;i<l.n;i++){ l.b[i].ch=inter?a->ch:1; l.b[i].n=fr*bs*l.b[i].ch; l.b[i].p=(char*)au.tmp+i*65536*4; memset(l.b[i].p,0,l.b[i].n); }
    struct { double st; uint64_t host; double rs; uint64_t wc; char smpte[24]; uint32_t fl,res; } ts={0}; ts.st=au.pos; ts.fl=1; ts.rs=1; uint32_t fl=0; if(au.cb.f(au.cb.ref,&fl,&ts,0,fr,&l)) return; au.pos+=fr;
    int step=inter?a->ch:1; for(int c=0;c<2;c++){ int s=c<(int)a->ch?c:0; void *p=inter?l.b[0].p:l.b[s].p; int k=inter?s:0; for(int i=0;i<fr;i++) out[i*2+c]=flt?((float*)p)[i*step+k]:bs==2?((int16_t*)p)[i*step+k]/32768.f:((int32_t*)p)[i*step+k]/2147483648.f; } }
static void *find(void*a,void*b){ return a?0:&au; } static int inew(void*c,void**o){ *o=&au; au.in=(ASBD){48000,0x6c70636d,9,8,1,8,2,32,0}; return 0; } static int ok(void){ return 0; }
static void started(void);
static int start(void*u){ if(!au.dev){ struct spec w={0},g; w.freq=au.in.rate; w.format=0x8120; w.ch=2; w.samples=frames; w.cb=fill; SDLF(int,SDL_InitSubSystem,(unsigned))(16); au.dev=SDLF(unsigned,SDL_OpenAudioDevice,(const char*,int,void*,void*,int))(0,0,&w,&g,0); fprintf(stderr,"sound: %.0f Hz, %u channels in, flags %x, %s\n",au.in.rate,au.in.ch,au.in.flags,au.dev?"playing":SDLF(char*,SDL_GetError,(void))()); if(au.dev) fprintf(stderr,"sound: through %s, pieces of %d\n",SDLF(char*,SDL_GetCurrentAudioDriver,(void))(),g.samples); } SDLF(void,SDL_PauseAudioDevice,(unsigned,int))(au.dev,0); started(); return 0; }
static int running; static struct { void (*f)(void*,void*,uint32_t,uint32_t,uint32_t); void *u; } lis; static int addl(void*u,uint32_t id,void*f,void*ud){ if(id==2001){ lis.f=f; lis.u=ud; } return 0; } static void tell(int r){ running=r; if(lis.f) lis.f(lis.u,&au,2001,0,0); }
/* seconds from the mixer to the loudspeaker: four mixer blocks of 1024, and two of the sound device */
double tl_sound_delay(void){ return 4096/48000.+2.*frames/48000.; }
static int stop(void*u){ int was=running; if(au.dev) SDLF(void,SDL_PauseAudioDevice,(unsigned,int))(au.dev,1); if(was) tell(0); return 0; } static int disp(void*u){ if(au.dev) SDLF(void,SDL_CloseAudioDevice,(unsigned))(au.dev); au.dev=0; return 0; }
static void started(void){ tell(1); }
static int setp(void*u,uint32_t id,uint32_t sc,uint32_t el,const void*d,uint32_t n){ tl_logf("audio set %u scope %u el %u size %u\n",id,sc,el,n); if(id==8&&sc==1&&el==0){ memcpy(&au.in,d,sizeof au.in); tl_logf("audio format %.0f Hz flags %x ch %u bits %u\n",au.in.rate,au.in.flags,au.in.ch,au.in.bits); } if(id==23) memcpy(&au.cb,d,sizeof au.cb); return 0; }
static int getp(void*u,uint32_t id,uint32_t sc,uint32_t el,void*d,uint32_t*n){ tl_logf("audio get %u scope %u el %u size %u\n",id,sc,el,*n); if(id==8){ ASBD o={48000,0x6c70636d,9,8,1,8,2,32,0}; memcpy(d,sc==1?&au.in:&o,*n<sizeof o?*n:sizeof o); return 0; } if(id==2000||id==14||id==15){ *(uint32_t*)d=id==2000?1:4096; return 0; } if(id==2001){ *(uint32_t*)d=running; return 0; } if(id==2003){ *(uint32_t*)d=1; return 0; } memset(d,0,*n); return -10879; }
static int geti(void*u,uint32_t id,uint32_t sc,uint32_t el,uint32_t*n,uint8_t*w){ if(n)*n=id==8?40:id==19?0:4; if(w)*w=1; return id==19?-10879:0; }
struct addr { uint32_t sel,scope,el; };
#define CC(a,b,c,d) ((uint32_t)(a)<<24|(b)<<16|(c)<<8|(d))
static int osize(uint32_t o,struct addr*a,uint32_t q,void*qd,uint32_t*n){ switch(a->sel){ case CC('d','e','v','#'): *n=4; break; case CC('s','l','a','y'): *n=24; break; case CC('s','f','m','a'): *n=56; break; case CC('s','r','n','d'): *n=32; break; case CC('n','s','r','#'): case CC('f','s','z','#'): *n=16; break; case CC('l','n','a','m'): case CC('u','i','d',' '): case CC('n','s','r','t'): *n=8; break; default: *n=4; } return 0; }
static int oget(uint32_t o,struct addr*a,uint32_t q,void*qd,uint32_t*n,void*d){ tl_logf("audio device %u '%c%c%c%c' size %u\n",o,a->sel>>24,a->sel>>16,a->sel>>8,a->sel,*n);
    switch(a->sel){ case CC('d','e','v','#'): case CC('d','O','u','t'): case CC('d','I','n',' '): *(uint32_t*)d=1; *n=4; return 0; case CC('n','s','r','t'): *(double*)d=48000; *n=8; return 0; case CC('f','s','i','z'): *(uint32_t*)d=frames; return 0;
      case CC('l','n','a','m'): case CC('u','i','d',' '): *(void**)d=tl_str("Default output"); return 0; case CC('s','f','m','a'): { struct { ASBD a; double lo,hi; } x={{48000,0x6c70636d,9,8,1,8,2,32,0},48000,48000}; if(*n<56) return 0x77686f3f; memcpy(d,&x,56); *n=56; return 0; } case CC('s','r','n','d'): { uint32_t l[8]={101u<<16|2}; memcpy(d,l,*n<32?*n:32); return 0; } case CC('n','s','r','#'): case CC('f','s','z','#'): { double *r=d; r[0]=a->sel==CC('n','s','r','#')?48000:64; r[1]=a->sel==CC('n','s','r','#')?48000:4096; *n=16; return 0; } case CC('n','a','m','e'): case CC('m','a','k','r'): snprintf(d,*n,"Default output"); return 0;
      case CC('s','l','a','y'): { struct abl*l=d; l->n=a->scope==CC('i','n','p','t')?0:1; if(*n>=24){ l->b[0].ch=2; l->b[0].n=0; l->b[0].p=0; } return 0; } case CC('l','i','v','n'): *(uint32_t*)d=1; return 0; default: memset(d,0,*n); return 0x77686f3f; } }
static int oset(uint32_t o,struct addr*a,uint32_t q,void*qd,uint32_t n,void*d){ if(a->sel==CC('f','s','i','z')){ int f=*(uint32_t*)d; if(f>=128&&f<=4096) frames=f; } return 0; }
static struct { const char *n; void *p; } t[]={{"_AudioComponentFindNext",find},{"_AudioComponentInstanceNew",inew},{"_AudioComponentInstanceDispose",disp},{"_AudioUnitInitialize",ok},{"_AudioUnitUninitialize",ok},{"_AudioOutputUnitStart",start},{"_AudioOutputUnitStop",stop},{"_AudioUnitSetProperty",setp},{"_AudioUnitGetProperty",getp},{"_AudioUnitGetPropertyInfo",geti},{"_AudioUnitAddPropertyListener",addl},{"_AudioUnitRender",ok},{"_AudioObjectGetPropertyDataSize",osize},{"_AudioObjectGetPropertyData",oget},{"_AudioObjectSetPropertyData",oset},{"_AudioObjectAddPropertyListener",ok},{"_AudioObjectRemovePropertyListener",ok},{0,0}};
void *audio_lookup(const char *n){ for(int i=0;t[i].n;i++) if(!strcmp(t[i].n,n)) return t[i].p; return 0; }
