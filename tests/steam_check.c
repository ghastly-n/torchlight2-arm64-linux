/* Linux program: asks the running Steam the same things as the game does before it goes online, and shows each answer.
   It never shows the ticket, the account number or the account name.  gcc -O1 -w tests/steam_check.c -o steam_check -ldl; start with "userpages 4k" */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>
#define V(o,i,r,a) ((r(*)a)((*(void***)(o))[i]))
struct msg { int user,cb; void *p; int n; };
static char (*getcb)(int,void*); static void (*freecb)(int); static int pipe_,ticket,got;
static void pump(int ms){ for(int t=0;t<ms;t+=20){ struct msg m; while(getcb(pipe_,&m)){ if(m.cb==168){ int *d=m.p; printf("  ticket answer: result %d (1 is good), %d bytes, for our request: %s\n",d[1],d[2],d[0]==ticket?"yes":"no"); got=1; } else if(m.cb>=101&&m.cb<=103) printf("  Steam says: %s\n",m.cb==101?"connected to its servers":m.cb==102?"could not connect to its servers":"lost its servers"); freecb(pipe_); } usleep(20000); } }
int main(int c,char**v){ setvbuf(stdout,0,_IONBF,0); char p[1024]; void *h=0; const char *f[]={"%s/.steam/sdkarm64/steamclient.so","%s/.local/share/Steam-ARM64/linuxarm64/steamclient.so","%s/.steam/root/linuxarm64/steamclient.so"};
    for(int i=0;i<3&&!h;i++){ snprintf(p,sizeof p,f[i],getenv("HOME")); h=dlopen(p,RTLD_NOW|RTLD_LOCAL); if(!h) printf("  %s\n",dlerror()); } if(!h){ puts("Steam's file was not found"); return 1; }
    printf("already set before: SteamAppId=%s SteamGameId=%s\n",getenv("SteamAppId")?:"-",getenv("SteamGameId")?:"-"); if(!getenv("NOSET")){ setenv("SteamAppId","200710",1); setenv("SteamGameId","200710",1); }
    void *(*mk)(const char*,int*)=dlsym(h,"CreateInterface"); getcb=dlsym(h,"Steam_BGetCallback"); freecb=dlsym(h,"Steam_FreeLastCallback"); void *cl=mk("SteamClient023",0); if(!cl||!getcb||!freecb){ puts("Steam's file is different from expected"); return 1; }
    pipe_=V(cl,0,int,(void*))(cl); int u=pipe_?V(cl,2,int,(void*,int))(cl,pipe_):0; printf("1. connected to Steam: %s, signed in: %s\n",pipe_?"yes":"NO",u?"yes":"NO"); if(!u) return 1;
    void *us=V(cl,12,void*,(void*,int,int,const char*))(cl,u,pipe_,"SteamUser023"),*ut=V(cl,12,void*,(void*,int,int,const char*))(cl,0,pipe_,"SteamUtils011"),*ap=V(cl,12,void*,(void*,int,int,const char*))(cl,u,pipe_,"STEAMAPPS_INTERFACE_VERSION008");
    printf("2. parts: user %s, utilities %s, apps %s\n",us?"ok":"NO",ut?"ok":"NO",ap?"ok":"NO"); if(!us||!ut) return 1;
    for(int i=0;i<4;i++){ int on=V(us,1,char,(void*))(us)&1; printf("3. Steam is online (BLoggedOn): %s\n",on?"yes":"NO"); if(on) break; pump(1500); }
    printf("4. game number: %u (must be 200710)",V(ut,8,unsigned,(void*))(ut)); puts("");
    printf("   to check the order of the questions: %u %u (should be 1 1)\n",V(ut,2,unsigned,(void*))(ut),V(ut,3,unsigned,(void*))(ut)>1700000000); if(ap) printf("   you own the game: %s\n",V(ap,0,char,(void*))(ap)&1?"yes":"no");
    ticket=V(us,14,int,(void*,const char*))(us,"tl2-online-v1"); printf("5. ticket for the online service: %s\n",ticket?"requested":"REFUSED"); pump(ticket?8000:500); if(ticket&&!got) puts("  no answer from Steam in 8 seconds"); if(ticket) V(us,17,void,(void*,int))(us,ticket);
    V(cl,4,void,(void*,int,int))(cl,pipe_,u); V(cl,1,char,(void*,int))(cl,pipe_); puts("done"); _exit(0); }
