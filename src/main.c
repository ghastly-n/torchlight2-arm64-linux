#define _GNU_SOURCE
#include "macho.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <libgen.h>
#include <locale.h>
#include <sys/stat.h>
extern void shims_start(void); extern char **environ;
#include <dlfcn.h>
static void where(const char *t, void *p){ long o=0; const char *n=macho_name(p,&o); Image *im=macho_find(p); Dl_info d; if(!im&&dladdr(p,&d)){ fprintf(stderr,"  %s %s+%ld [%s +%lx]\n",t,d.dli_sname?d.dli_sname:"?",d.dli_saddr?(long)((char*)p-(char*)d.dli_saddr):0,strrchr(d.dli_fname,'/')?strrchr(d.dli_fname,'/')+1:d.dli_fname,(long)((char*)p-(char*)d.dli_fbase)); return; } fprintf(stderr,"  %s %s+%ld [%s] %p\n",t,n?n:"(system)",o,im?im->name:"-",p); if(!im){ FILE*f=fopen("/proc/self/maps","r"); char l[512]; unsigned long a,b; while(f&&fgets(l,512,f)) if(sscanf(l,"%lx-%lx",&a,&b)==2&&(uintptr_t)p>=a&&(uintptr_t)p<b) fprintf(stderr,"     %s",l); if(f)fclose(f);} }
static void crash(int s, siginfo_t *si, void *u){ static int in; if(in++) _exit(139); mcontext_t *m=&((ucontext_t*)u)->uc_mcontext; fprintf(stderr,"\ncrash: signal %d at address %p\n",s,si->si_addr); where("in",(void*)m->pc); where("from",(void*)m->regs[30]);
    for(int i=0;i<30;i+=6) fprintf(stderr,"  x%d: %llx %llx %llx %llx %llx %llx\n",i,(long long)m->regs[i],(long long)m->regs[i+1],(long long)m->regs[i+2],(long long)m->regs[i+3],(long long)m->regs[i+4],(long long)m->regs[i+5]);
    uintptr_t *fp=(void*)m->regs[29]; for(int i=0;i<30&&fp&&!((uintptr_t)fp&7)&&(uintptr_t)fp>0x10000;i++){ where("called by",(void*)(fp[1]&0xffffffffffffull)); uintptr_t *n=(void*)fp[0]; if(n<=fp) break; fp=n; } _exit(139); }
/* The game defaults to Metal on a Mac. Linux has OpenGL, which the game also offers (OPENGL :1 in its settings). */
static void use_opengl(void){
    char p[1100]; const char *x=getenv("XDG_DATA_HOME"),*h=getenv("HOME"); if(x&&*x) snprintf(p,900,"%s",x); else snprintf(p,900,"%s/.local/share",h?h:"");
    strcat(p,"/Runic Games"); mkdir(p,0755); strcat(p,"/Torchlight 2"); mkdir(p,0755); strcat(p,"/local_settings.txt");
    static const char key[]="OPENGL :"; char k16[32]; int kn=0; for(const char *c=key;*c;c++){ k16[kn++]=*c; k16[kn++]=0; }
    FILE *f=fopen(p,"rb+"); if(f){ static char b[262144]; size_t n=fread(b,1,sizeof b,f); char *q=memmem(b,n,k16,kn); if(q&&(q[kn]=='2'||q[kn]=='3')){ fseek(f,q-b+kn,SEEK_SET); fputc('1',f); fprintf(stderr,"graphics: OpenGL selected\n"); } fclose(f); if(q) return; if(n) return; }
    f=fopen(p,"wb"); if(!f) return; fputs("\xff\xfe",f); for(const char *c="OPENGL :1\nNATIVE_METAL_MIGRATED :1\nMETAL_DEFAULT_MIGRATED :1\n";*c;c++){ fputc(*c,f); fputc(0,f); } fclose(f); fprintf(stderr,"graphics: OpenGL set for the first start\n"); }
int main(int argc, char **argv){
    setlocale(LC_CTYPE,"C.UTF-8"); if(getenv("TL2_QUIET")) tl_log_on=0; if(argc<2){ fprintf(stderr,"usage: tl2 Torchlight2.app/Contents/MacOS/Torchlight2 [options]\n"); return 2; }
    static char st[65536]; stack_t ss={.ss_sp=st,.ss_size=sizeof st}; sigaltstack(&ss,0); struct sigaction sa={.sa_sigaction=crash,.sa_flags=SA_SIGINFO|SA_ONSTACK}; sigaction(SIGSEGV,&sa,0); sigaction(SIGBUS,&sa,0); sigaction(SIGILL,&sa,0); sigaction(SIGABRT,&sa,0); sigaction(SIGTRAP,&sa,0); sigaction(SIGFPE,&sa,0);
    char *full=realpath(argv[1],0); if(!full){ perror(argv[1]); return 2; } char t[1024]; snprintf(t,sizeof t,"%s",full); char *d=dirname(t); char *b=strrchr(d,'/'); if(b&&!strcmp(b,"/MacOS")) *b=0; snprintf(g_appdir,sizeof g_appdir,"%s",d);
    use_opengl(); shims_start(); Image *im=macho_load(full); if(!im){ fprintf(stderr,"cannot load %s\n",full); return 1; }
    const char *ex[]={"libRenderSystem_GL.dylib","libPlugin_OctreeSceneManager.dylib","libCEGUIExpatParser.dylib","libCEGUIFreeImageImageCodec.dylib"}; if(getenv("TL2_INITONLY")) for(int i=0;i<4;i++){ Image *p=macho_load(ex[i]); if(p) macho_init(p,0,0,0); else fprintf(stderr,"no %s\n",ex[i]); }
    fprintf(stderr,"loaded %d programs and libraries\n",g_nimg); argv[1]=full; macho_init(im,argc-1,argv+1,environ);
    if(getenv("TL2_INITONLY")||!im->entry){ fprintf(stderr,"all start-up code ran\n"); _exit(0); }
    char *apple[]={full,0}; int r=((int(*)(int,char**,char**,char**))(im->base+im->entry))(argc-1,argv+1,environ,apple); fprintf(stderr,"main returned %d\n",r); fflush(0); extern int tl_restart; _exit(tl_restart?42:r); }
