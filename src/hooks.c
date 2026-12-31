/* Replaces a few functions inside the game to make it smoother. Every one can call the original.
   TL2_NOHOOKS=1 runs the game exactly as it came. The offsets are for build 1.27.0.1 only, which is checked first. */
#define _GNU_SOURCE
#include "macho.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <sys/mman.h>
#define AT(p,o,t) (*(t*)((char*)(p)+(o)))
static double now(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }
static uint8_t *G;                                                  /* where the game is in memory */
/* ---- patching: jump to ours; the first four instructions move to a piece of code that continues the original ---- */
static uint32_t *pool; static int used;
static int movable(uint32_t w){ return !((w&0x1f000000)==0x10000000||(w&0x7c000000)==0x14000000||(w&0x7e000000)==0x34000000||(w&0x7e000000)==0x36000000||(w&0xff000010)==0x54000000||(w&0x3b000000)==0x18000000||(w&0xfe000000)==0xd6000000); }
int tl_hook(void *f, void *mine, void **orig){
    uint32_t *p=f; if(!pool){ pool=mmap(0,65536,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANONYMOUS,-1,0); if(pool==MAP_FAILED){ pool=0; return 0; } }
    for(int i=0;i<4;i++) if(!movable(p[i])) return 0;
    uint32_t *t=pool+used; used+=8; memcpy(t,p,16); t[4]=0x58000051; /* ldr x17,+8 */ t[5]=0xd61f0220; /* br x17 */ *(uint64_t*)(t+6)=(uint64_t)(p+4); __builtin___clear_cache((char*)t,(char*)(t+8)); if(orig) *orig=t;
    uintptr_t a=(uintptr_t)p&~0x3fffull; size_t n=(uintptr_t)p+16>a+0x4000?0x8000:0x4000; if(mprotect((void*)a,n,PROT_READ|PROT_WRITE)) return 0;
    p[0]=0x58000051; p[1]=0xd61f0220; *(uint64_t*)(p+2)=(uint64_t)mine; mprotect((void*)a,n,PROT_READ|PROT_EXEC); __builtin___clear_cache((char*)p,(char*)(p+4)); return 1; }
/* ---- 1. the scene's drawing surfaces are rebuilt once, when a side panel has stopped moving ---- */
#define REST 0.06
#define LONGEST 0.7
static int (*vp_w)(void*),(*vp_h)(void*); static void (*o_scale)(void*); static uint32_t deferred,rebuilt;
static void h_scale(uint8_t *g){ static int pw,ph; static double since,began; void *vp=AT(g,0x80,void*);
    if(vp&&AT(g,0x46a,uint8_t)){ int w=vp_w(vp),h=vp_h(vp); if(w!=AT(g,0x474,int)||h!=AT(g,0x478,int)){ double t=now(); if(w!=pw||h!=ph){ pw=w; ph=h; since=t; if(!began) began=t; } if(t-since<REST&&t-began<LONGEST){ deferred++; return; } rebuilt++; } }
    began=0; o_scale(g); }
static void (*o_enable)(void*,void*,void*,int);
static void h_enable(void *m,void *vp,void *name,int on){ uintptr_t ra=(uintptr_t)__builtin_return_address(0)&0xffffffffffffull, f=(uintptr_t)G+0x15ab9c4;
    if(ra>f&&ra<f+0x280){ static int pw,ph,skip; static double since,began; if(!on){ int w=vp_w(vp),h=vp_h(vp); double t=now(); if(w!=pw||h!=ph){ pw=w; ph=h; since=t; if(!began) began=t; } skip=t-since<REST&&t-began<LONGEST; if(!skip) began=0; }
        if(skip){ AT(G,0x6d7338c,uint8_t)=1; /* still to do */ return; } }
    o_enable(m,vp,name,on); }
/* ---- 2. opening the inventory does not rebuild the hero's looks unless something changed ---- */
typedef struct { void *ward,*inv; void *slot[40]; int n,helm,set; } Sig; static Sig sigs[8]; static int sn; static uint32_t kept,ward_runs; static __thread int from_panel;
static void *(*g_client)(void),*(*g_settings)(void); static int (*g_flag)(void*,int),(*g_int)(void*,unsigned);
static void sig_make(Sig *s,void *w,uint8_t *inv){ memset(s,0,sizeof *s); s->ward=w; s->inv=inv; s->n=inv?AT(inv,0x48,int):0; uint32_t c=inv?AT(inv,0x4c,uint32_t):0; uint8_t **a=inv?AT(inv,0x40,uint8_t**):0; for(int i=0;i<s->n&&i<40;i++){ uint8_t *e=a[c>(uint32_t)i?i:0]; s->slot[i]=e?AT(e,0x68,void*):0; }
    void *cl=g_client(),*st=g_settings(); s->helm=cl?g_flag(cl,0x20)&1:0; s->set=st?g_int(st,AT(G,0x7a895ac,uint32_t)):0; }
static void (*o_ward)(void*,void*,int);
static void h_ward(void *w,void *inv,int force){ o_ward(w,inv,force); ward_runs++; Sig *s=0; for(int i=0;i<8;i++) if(sigs[i].ward==w) s=&sigs[i]; if(!s) s=&sigs[sn++&7]; if(force&&inv&&AT(inv,0x48,int)<=40) sig_make(s,w,inv); else memset(s,0,sizeof *s); }
static void (*o_uw)(uint8_t*,int);
static void h_uw(uint8_t *c,int force){ if(from_panel){ void *w=AT(c,0x7e8,void*); uint8_t *inv=AT(c,0x768,uint8_t*); if(w&&inv&&AT(inv,0x48,int)<=40) for(int i=0;i<8;i++) if(sigs[i].ward==w){ Sig s; sig_make(&s,w,inv); if(!memcmp(&s,&sigs[i],sizeof s)){ kept++; return; } } } o_uw(c,force); }
static void (*o_inv)(void*,int,void*); static void h_inv(void *a,int e,void *o){ from_panel++; o_inv(a,e,o); from_panel--; }
/* ---- 3. PNG pictures are decoded once and copied afterwards ---- */
typedef struct { uint64_t h; uint32_t n; int fl; void *d; size_t sz; uint32_t use; } Pic; static Pic pics[256]; static size_t pictot; static uint32_t picuse,pichit; static pthread_mutex_t pl=PTHREAD_MUTEX_INITIALIZER;
static void *(*fi_clone)(void*); static void (*fi_unload)(void*); static int (*fi_acq)(void*,uint8_t**,uint32_t*); static long (*fi_tell)(void*); static unsigned (*fi_size)(void*); static void *(*o_load)(int,void*,int);
static uint64_t hash(const uint8_t *p,size_t n){ uint64_t h=0x9e3779b97f4a7c15ull^n,k; for(;n>=8;p+=8,n-=8){ memcpy(&k,p,8); h=(h^k)*0xff51afd7ed558ccdull; h^=h>>32; } k=0; memcpy(&k,p,n); h=(h^k)*0xc4ceb9fe1a85ec53ull; return h^h>>29; }
#define PICMAX (96u<<20)
static void *h_load(int fif,void *m,int fl){ uint8_t *p=0; uint32_t n=0; if(fif!=13||!fi_size||!fi_tell||!fi_acq||!fi_clone||!fi_unload||fi_tell(m)||!fi_acq(m,&p,&n)||n<64) return o_load(fif,m,fl); uint64_t h=hash(p,n);
    pthread_mutex_lock(&pl); for(int i=0;i<256;i++) if(pics[i].d&&pics[i].h==h&&pics[i].n==n&&pics[i].fl==fl){ pics[i].use=++picuse; pichit++; void *c=fi_clone(pics[i].d); pthread_mutex_unlock(&pl); return c; } pthread_mutex_unlock(&pl);
    void *d=o_load(fif,m,fl); if(!d) return d; size_t sz=fi_size(d); if(sz<16384||sz>PICMAX/4) return d; void *c=fi_clone(d); if(!c) return d;
    pthread_mutex_lock(&pl); for(;;){ int f=-1,old=-1; for(int i=0;i<256;i++){ if(!pics[i].d) f=i; else if(old<0||pics[i].use<pics[old].use) old=i; } if(f>=0&&pictot+sz<=PICMAX){ pics[f]=(Pic){h,n,fl,c,sz,++picuse}; pictot+=sz; break; } fi_unload(pics[old].d); pictot-=pics[old].sz; pics[old].d=0; } pthread_mutex_unlock(&pl); return d; }
/* ---- 4. story videos: sound and picture together ----
   The game waited for a second of sound before starting it, which took the video player 0.3 s, and then played it 2% too fast for
   a quarter of a minute to catch up. Now the sound starts at once and at its own speed, and the picture waits for the
   short time the sound needs to get from the mixer to the loudspeaker. */
extern double tl_sound_delay(void); static int (*o_wait)(uint8_t*);
static int h_wait(uint8_t *b){ if(b&&AT(b,0x1b00,int)){ static uint8_t *of; static int epoch=-1; static double t0; if(b!=of||AT(b,0x1b28,int)!=epoch||(AT(b,0x1b04,int)==0&&t0!=AT(b,0x1b10,double)&&AT(b,0x1b18,double)<0.05)){ of=b; epoch=AT(b,0x1b28,int); t0=AT(b,0x1b10,double); AT(b,0x1b18,double)-=tl_sound_delay(); } } return o_wait(b); }
/* The game shows at most one new picture for each frame it draws, so below 30 frames per second the picture fell further and further
   behind the sound. Now pictures that are already too late are left out. The times go to the log. */
static int (*bk_ready)(void*,int),(*bk_async)(void*,uint32_t,uint32_t); static void (*bk_next)(void*); static void (*o_movie)(uint8_t*);
static double late(uint8_t *b,double *per){ double r=AT(b,0x14,uint32_t),d=AT(b,0x18,uint32_t); uint32_t f=AT(b,0xc,uint32_t); *per=r>0?d/r:1; if(!AT(b,0x1b00,int)||AT(b,0x1b04,int)) return 0; return AT(b,0x1b18,double)+now()-AT(b,0x1b10,double)-(AT(b,0x830,uint32_t)*(double)AT(b,8,uint32_t)+(f?f-1:0))**per; }
static void h_movie(uint8_t *m){ static uint8_t *of; static uint32_t shown,left,drawn; static double t0,worst,sum; uint8_t **in=AT(m,0x10,uint8_t**),*b=in?*in:0; double per,l; int skip=0;
    if(b&&bk_ready&&bk_next&&bk_async){ uint32_t *n=&AT(m,0x20,uint32_t),total=AT(b,8,uint32_t); if(b!=of){ of=b; shown=left=drawn=0; worst=sum=0; t0=now(); fprintf(stderr,"video: %ux%u, %u pictures, %.2f a second\n",AT(b,0,uint32_t),AT(b,4,uint32_t),total,AT(b,0x14,uint32_t)/(double)AT(b,0x18,uint32_t)); }
        for(int i=0;i<8&&*n+2<total&&(l=late(b,&per))>per;i++){ if(!bk_ready(b,40000)) break; bk_next(b); ++*n; left++; bk_async(b,0,1); skip=1; }
        if(skip) bk_ready(b,40000); /* microseconds; the game itself waits 1 ms and otherwise shows nothing this time */
        uint32_t before=*n; o_movie(m); drawn++; in=AT(m,0x10,uint8_t**); if(!in||*in!=b){ of=0; return; } if(*n>before){ shown++; l=late(b,&per)+per; sum+=l; if(l>worst) worst=l; }
        if(now()-t0>=5||(*n>=total&&shown)){ fprintf(stderr,"video: at picture %u, %.0f frames a second, shown %u, left out %u, picture behind its clock: %.0f ms on average, %.0f ms at most\n",*n,drawn/(now()-t0),shown,left,shown?sum/shown*1000:0,worst*1000); shown=left=drawn=0; sum=worst=0; t0=now(); } return; }
    o_movie(m); }
void *tl_override(const char *name, void *a){ if(!a||getenv("TL2_NOHOOKS")) return a;
    if(!strcmp(name,"_FreeImage_LoadFromMemory")&&a!=(void*)h_load){ o_load=a; return h_load; } if(!strcmp(name,"_BinkWait")&&a!=(void*)h_wait){ o_wait=a; return h_wait; } return a; }
/* ---- 5. the game's own messages about going online (steps and error codes, no account data) go to the log ---- */
int i_snprintf(char*,size_t,const char*,void*); static void (*o_vlog)(int,int,const char*,void**),(*set_log)(int,int);
static void h_vlog(int area,int level,const char *f,void **va){ if(f&&va&&!strncmp(f,"OnlineDiag",10)){ char b[600]; i_snprintf(b,sizeof b,f,*va); fprintf(stderr,"%s\n",b); } o_vlog(area,level,f,va); }
void tl_online(void){ if(set_log&&o_vlog) set_log(3,1); }
/* ---- set-up ---- */
static int done;
#define H(im,sym,mine,orig) do{ void *f_=macho_sym(im,sym); if(!f_||!tl_hook(f_,mine,(void**)&orig)) fprintf(stderr,"smoothing: could not change %s\n",sym); else done++; }while(0)
extern void fixes_hook(Image*),sounds_hook(Image*);
void tl_hooks(Image *im){ if(getenv("TL2_NOHOOKS")) return;
    if(!strcmp(im->name,"libFreeImage.dylib")){ fi_clone=macho_sym(im,"_FreeImage_Clone"); fi_unload=macho_sym(im,"_FreeImage_Unload"); fi_acq=macho_sym(im,"_FreeImage_AcquireMemory"); fi_tell=macho_sym(im,"_FreeImage_TellMemory"); fi_size=macho_sym(im,"_FreeImage_GetDIBSize"); }
    if(strcmp(im->name,"Torchlight2")) return; G=im->base;
    struct { const char *n; uint32_t o; } chk[]={{"__ZN5CGame24updateViewportDimensionsEb",0x15ab9c4},{"__ZN5CGame17updateRenderScaleEv",0x15a75c4},{"__ZN9CWardrobe6updateEP10CInventoryb",0x2518b5c},{"__ZN10CCharacter14updateWardrobeEb",0x2b01a98},{"__ZN22CUIInventoryController15inputLogicEventE13EINPUT_EVENTSP17CEditorBaseObject",0x3c1407c}};
    for(int i=0;i<5;i++) if(macho_sym(im,chk[i].n)!=G+chk[i].o){ fprintf(stderr,"smoothing: a different version of the game, left as it is\n"); return; }
    fixes_hook(im); sounds_hook(im);
    Image *og=0; for(int i=0;i<g_nimg;i++) if(!strcmp(g_img[i]->name,"libOgre.1.dylib")) og=g_img[i];
    if(og&&(vp_w=macho_sym(og,"__ZNK4Ogre8Viewport14getActualWidthEv"))&&(vp_h=macho_sym(og,"__ZNK4Ogre8Viewport15getActualHeightEv"))){
        H(og,"__ZN4Ogre17CompositorManager20setCompositorEnabledEPNS_8ViewportERKNSt3__112basic_stringIcNS3_11char_traitsIcEENS3_9allocatorIcEEEEb",h_enable,o_enable); H(im,"__ZN5CGame17updateRenderScaleEv",h_scale,o_scale); }
    g_client=macho_sym(im,"__ZN11CGameClient12getSingletonEv"); g_settings=macho_sym(im,"__ZN9CSettings12getSingletonEv"); g_flag=macho_sym(im,"__ZN11CGameClient21getClientUserDataFlagE13ECLIENT_FLAGS"); g_int=macho_sym(im,"__ZN20CDynamicPropertyFile6GetIntEj");
    if(g_client&&g_settings&&g_flag&&g_int){ H(im,"__ZN9CWardrobe6updateEP10CInventoryb",h_ward,o_ward); H(im,"__ZN10CCharacter14updateWardrobeEb",h_uw,o_uw); H(im,"__ZN22CUIInventoryController15inputLogicEventE13EINPUT_EVENTSP17CEditorBaseObject",h_inv,o_inv); }
    for(int i=0;i<g_nimg;i++) if(!strcmp(g_img[i]->name,"libBink.dylib")){ bk_ready=macho_sym(g_img[i],"_BinkDoFrameAsyncWait"); bk_next=macho_sym(g_img[i],"_BinkNextFrame"); bk_async=macho_sym(g_img[i],"_BinkDoFrameAsync"); }
    H(im,"__ZN10CBinkMovie15updateAndRenderEv",h_movie,o_movie);
    set_log=macho_sym(im,"__ZN4core11setLogLevelE7LogArea8LogLevel"); H(im,"__ZN4core5VLogTIcEEv7LogArea8LogLevelPKT_RPc",h_vlog,o_vlog);
    { uint32_t *p=(uint32_t*)(G+0x40646dc); if(*p==0x52800cc9){ uintptr_t a=(uintptr_t)p&~0x3fffull; mprotect((void*)a,0x4000,PROT_READ|PROT_WRITE); *p=0x52800c89; /* 102% -> 100% */ mprotect((void*)a,0x4000,PROT_READ|PROT_EXEC); __builtin___clear_cache((char*)p,(char*)(p+1)); setenv("TL2_BINK_AUDIO_LEAD_MS","1300",0); done++; } else fprintf(stderr,"smoothing: could not change the video sound\n"); }
    fprintf(stderr,"smoothing: %d changes in place\n",done); }
extern void tl_pool_stats(char*,size_t);
void tl_hooks_stats(void){ static uint32_t l; uint32_t s=deferred+rebuilt+kept+ward_runs+pichit; if(s==l) return; l=s; char b[200]=""; tl_pool_stats(b,sizeof b); fprintf(stderr,"smoothing: surfaces rebuilt %u (put off %u frames), looks rebuilt %u (kept %u), pictures reused %u%s\n",rebuilt,deferred,ward_runs,kept,pichit,b); }
