/* The part of Valve's libsteam_api the game links to, talking to the ARM Linux steamclient.so
   that comes with the installed Steam. Without a running Steam it says so, as the original does. */
#define _GNU_SOURCE
#include "macho.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
static void *hc, *client; static int pipe_, user_; static uintptr_t gen=1;
static void *(*mkif)(const char*,int*); static char (*getcb)(int,void*); static void (*freecb)(int); static char (*getres)(int,uint64_t,void*,int,int,char*);
#define VT(o,i) ((*(void***)(o))[i])
typedef struct CB { void **vt; uint8_t flags; int id; } CB;       /* CCallbackBase */
static struct { CB *c; int id; } cbs[512]; static int ncb;
static struct { CB *c; uint64_t call; } res[512]; static int nres;
static pthread_mutex_t lk=PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
static int fail(char *m,int code,const char *w){ fprintf(stderr,"Steam: %s\n",w); if(m) snprintf(m,1024,"%s",w); return code; }
int st_init(const char *versions, char *msg){
    if(pipe_) return 0;
    /* which game this is; Steam's file looks for it while it is being loaded, as if Steam had started the game */
    setenv("SteamAppId","200710",1); setenv("SteamGameId","200710",1); setenv("SteamOverlayGameId","200710",0);
    const char *h=getenv("HOME"); char p[1024];
    const char *f[]={"%s/.steam/sdkarm64/steamclient.so","%s/.local/share/Steam-ARM64/linuxarm64/steamclient.so","%s/.steam/root/linuxarm64/steamclient.so"};
    for(int i=0;i<3&&!hc;i++){ snprintf(p,sizeof p,f[i],h?h:""); hc=dlopen(p,RTLD_NOW|RTLD_LOCAL); if(hc) fprintf(stderr,"Steam: using %s\n",p); else tl_logf("Steam: %s\n",dlerror()); }
    if(!hc) return fail(msg,2,"no ARM steamclient.so found");
    mkif=dlsym(hc,"CreateInterface"); getcb=dlsym(hc,"Steam_BGetCallback"); freecb=dlsym(hc,"Steam_FreeLastCallback"); getres=dlsym(hc,"Steam_GetAPICallResult");
    const char *v[]={"SteamClient023","SteamClient022","SteamClient021",0}; for(int i=0;v[i]&&mkif&&!client;i++){ client=mkif(v[i],0); if(client) tl_logf("Steam: %s\n",v[i]); }
    if(!client||!getcb||!freecb||!getres) return fail(msg,3,"this steamclient.so is too different");
    /* TL2_STEAMWAIT: seconds to wait for a Steam that is still starting */
    for(int left=getenv("TL2_STEAMWAIT")?atoi(getenv("TL2_STEAMWAIT")):0;;left--){
        pipe_=((int(*)(void*))VT(client,0))(client); if(pipe_){ user_=((int(*)(void*,int))VT(client,2))(client,pipe_); if(user_) break; ((char(*)(void*,int))VT(client,1))(client,pipe_); }
        int had=pipe_; pipe_=0; if(left<=0) return had?fail(msg,1,"nobody is signed in to Steam"):fail(msg,2,"Steam is not running"); sleep(1); }
    gen++; { void *ut=((void*(*)(void*,int,int,const char*))VT(client,12))(client,0,pipe_,"SteamUtils011"); fprintf(stderr,"Steam: connected, game number %u\n",ut?((unsigned(*)(void*))VT(ut,8))(ut):0); } return 0; }
void st_shutdown(void){ if(!pipe_) return; ((void(*)(void*,int,int))VT(client,4))(client,pipe_,user_); ((char(*)(void*,int))VT(client,1))(client,pipe_); pipe_=user_=0; gen++; }
int st_user(void){ return user_; }
void *st_iface(int u, const char *ver){ if(!pipe_) return 0; void *r=((void*(*)(void*,int,int,const char*))VT(client,12))(client,u,pipe_,ver); tl_logf("Steam: interface %s %s\n",ver,r?"ok":"MISSING"); return r; }
void *st_context(struct { void (*f)(void*); uintptr_t n; void *ctx[]; } *d){ if(d->n!=gen){ pthread_mutex_lock(&lk); if(d->n!=gen){ d->ctx[0]=0; if(pipe_) d->f(d->ctx); d->n=gen; } pthread_mutex_unlock(&lk); } return d->ctx; }
void st_reg(CB *c,int id){ pthread_mutex_lock(&lk); c->flags|=1; c->id=id; if(ncb<512){ cbs[ncb].c=c; cbs[ncb++].id=id; } pthread_mutex_unlock(&lk); }
void st_unreg(CB *c){ pthread_mutex_lock(&lk); c->flags&=~1; for(int i=0;i<ncb;i++) if(cbs[i].c==c) cbs[i--]=cbs[--ncb]; pthread_mutex_unlock(&lk); }
void st_regres(CB *c,uint64_t h){ pthread_mutex_lock(&lk); if(nres<512){ res[nres].c=c; res[nres++].call=h; } pthread_mutex_unlock(&lk); }
void st_unregres(CB *c,uint64_t h){ pthread_mutex_lock(&lk); for(int i=0;i<nres;i++) if(res[i].c==c&&res[i].call==h) res[i--]=res[--nres]; pthread_mutex_unlock(&lk); }
struct msg { int user,cb; void *p; int n; };
void st_run(void){ if(!pipe_) return; pthread_mutex_lock(&lk); struct msg m;
    static void (*frame)(int); static int t; if(!t){ t=1; frame=dlsym(hc,"Steam_RunCallbacks"); }
    while(getcb(pipe_,&m)){
        if(m.cb==703){ struct { uint64_t call; int cb; uint32_t n; } __attribute__((packed,aligned(4))) *d=m.p; for(int i=0;i<nres;i++) if(res[i].call==d->call){ CB *c=res[i].c; uint64_t h=d->call; int id=d->cb; void *b=calloc(1,d->n+16); char bad=0; if(getres(pipe_,h,b,d->n,id,&bad)){ res[i]=res[--nres]; ((void(*)(CB*,void*,char,uint64_t))c->vt[1])(c,b,bad,h); } free(b); break; } }
        else { CB *l[512]; int n=0; for(int i=0;i<ncb;i++) if(cbs[i].id==m.cb&&!(cbs[i].c->flags&2)) l[n++]=cbs[i].c; for(int i=0;i<n;i++) ((void(*)(CB*,void*))l[i]->vt[0])(l[i],m.p); }
        freecb(pipe_); }
    pthread_mutex_unlock(&lk); }
static struct { const char *n; void *p; } t[]={{"_SteamInternal_SteamAPI_Init",st_init},{"_SteamAPI_Shutdown",st_shutdown},{"_SteamAPI_GetHSteamUser",st_user},{"_SteamInternal_FindOrCreateUserInterface",st_iface},{"_SteamInternal_ContextInit",st_context},{"_SteamAPI_RegisterCallback",st_reg},{"_SteamAPI_UnregisterCallback",st_unreg},{"_SteamAPI_RegisterCallResult",st_regres},{"_SteamAPI_UnregisterCallResult",st_unregres},{"_SteamAPI_RunCallbacks",st_run},{0,0}};
void *steam_lookup(const char *n){ for(int i=0;t[i].n;i++) if(!strcmp(t[i].n,n)) return t[i].p; return 0; }
