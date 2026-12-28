/* SDL, OpenGL, zlib, curl: the Linux library of the same name, plus the few calls that differ. */
#define _GNU_SOURCE
#include "macho.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static struct { const char *k; const char *so[2]; void *h; int tried; } libs[]={{"libSDL2",{"libSDL2-2.0.so.0"}},{"OpenGL",{"libGL.so.1"}},{"libz.",{"libz.so.1"}},{"libexpat",{"libexpat.so.1"}},{"libcurl",{"libcurl.so.4","libcurl-gnutls.so.4"}},{"GLU",{"libGLU.so.1"}}};
void *media_lib(int i){ if(!libs[i].tried){ libs[i].tried=1; for(int k=0;k<2&&!libs[i].h&&libs[i].so[k];k++) libs[i].h=dlopen(libs[i].so[k],RTLD_NOW|RTLD_LOCAL); if(!libs[i].h) fprintf(stderr,"library %s is not installed\n",libs[i].so[0]); } return libs[i].h; }
#define SDLF(r,n,a) ((r(*)a)dlsym(media_lib(0),#n))
/* OpenGL calls with two 4-byte values on the stack: Apple puts both in one 8-byte slot */
void *gl_raw(const char *n){ static void *(*gp)(const char*); if(!gp) gp=SDLF(void*,SDL_GL_GetProcAddress,(const char*)); void *p=dlsym(media_lib(1),n); return p?p:gp(n); }
#define LO(s) ((int)(s))
#define HI(s) ((int)((s)>>32))
#define W3D(n) static void w_##n(int a,int b,int c,int d,int e,int f,int g,int h,uint64_t s,const void*p){ static void (*o)(int,int,int,int,int,int,int,int,int,int,const void*); if(!o) o=gl_raw(#n); o(a,b,c,d,e,f,g,h,LO(s),HI(s),p); }
W3D(glTexSubImage3D) W3D(glCompressedTexSubImage3D) W3D(glTexSubImage3DEXT) W3D(glCompressedTexSubImage3DARB)
#define WBL(n) static void w_##n(int a,int b,int c,int d,int e,int f,int g,int h,uint64_t s){ static void (*o)(int,int,int,int,int,int,int,int,int,int); if(!o) o=gl_raw(#n); o(a,b,c,d,e,f,g,h,LO(s),HI(s)); }
WBL(glBlitFramebuffer) WBL(glBlitFramebufferEXT)
/* The game's shaders for everything that moves give the distance for the mist as a negative number (the view looks along -z).
   Apple's driver ignores the sign; Mesa takes it as "in front of the mist", so people, monsters and lanterns stood out of it.
   Most of them also place an object with a single bone twice as far out as it is. They get the distance from the matrix that puts
   the object on the screen (its w is the distance), which every one of them has; the view matrix is never set for the "Enviro" ones.
   The one shader the developers had corrected keeps its formula. The shaders for shadows and for outlines behind walls keep their text. */
static unsigned fogged; unsigned tl_fogged(void){ return fogged; }
static void shsrc(const char *fn,unsigned sh,int n,const char *const*s,const int *len){ void (*o)(unsigned,int,const char*const*,const int*)=gl_raw(fn); static const char a[]="gl_FogFragCoord = fogPos.z",b[]="gl_FogFragCoord =-fogPos.z";
    if(n==1&&s&&s[0]&&!getenv("TL2_NOHOOKS")){ size_t l=len&&len[0]>=0?(size_t)len[0]:strlen(s[0]); char *c=malloc(l+1); memcpy(c,s[0],l); c[l]=0; char *p=strstr(c,a); if(p&&!strstr(c,"Caster")&&!strstr(c,"Behind")){ char *m=strstr(c,"(gl_ModelViewMatrix * blendPos)"); if(m&&strstr(c,"uniform mat4 viewProjectionMatrix;")){ memcpy(m,"(viewProjectionMatrix*blendPos)",31); p[sizeof a-2]='w'; } else memcpy(p,b,sizeof b-1); if(!fogged++) fprintf(stderr,"mist: corrected for things that move\n"); const char *q=c; int ll=l; o(sh,1,&q,&ll); free(c); return; } free(c); }
    o(sh,n,s,len); }
static void w_glShaderSource(unsigned a,int n,const char*const*s,const int*l){ shsrc("glShaderSource",a,n,s,l); } static void w_glShaderSourceARB(unsigned a,int n,const char*const*s,const int*l){ shsrc("glShaderSourceARB",a,n,s,l); }
static const struct { const char *n; void *p; } glw[]={{"glShaderSource",w_glShaderSource},{"glShaderSourceARB",w_glShaderSourceARB},{"glTexSubImage3D",w_glTexSubImage3D},{"glCompressedTexSubImage3D",w_glCompressedTexSubImage3D},{"glTexSubImage3DEXT",w_glTexSubImage3DEXT},{"glCompressedTexSubImage3DARB",w_glCompressedTexSubImage3DARB},{"glBlitFramebuffer",w_glBlitFramebuffer},{"glBlitFramebufferEXT",w_glBlitFramebufferEXT},{0,0}};
static int glu2d(int t,int c,int w,int h,int f,int ty,const void*d){ ((void(*)(int,int,int))gl_raw("glTexParameteri"))(t,0x8191,1); ((void(*)(int,int,int,int,int,int,int,int,const void*))gl_raw("glTexImage2D"))(t,0,c,w,h,0,f,ty,d); return 0; }
static int glu1d(int t,int c,int w,int f,int ty,const void*d){ ((void(*)(int,int,int))gl_raw("glTexParameteri"))(t,0x8191,1); ((void(*)(int,int,int,int,int,int,int,const void*))gl_raw("glTexImage1D"))(t,0,c,w,0,f,ty,d); return 0; }
static const char *gluErr(unsigned e){ return "OpenGL error"; }
extern void *tl_pool_lookup(const char*);
void *gl_lookup(const char *n){ void *q=tl_pool_lookup(n); if(q&&gl_raw(n)) return q; for(int i=0;glw[i].n;i++) if(!strcmp(glw[i].n,n)) return glw[i].p; if(!strcmp(n,"gluErrorString")) return gluErr; if(!strcmp(n,"gluBuild2DMipmaps")) return glu2d; if(!strcmp(n,"gluBuild1DMipmaps")) return glu1d; return gl_raw(n); }
static char *s_basepath(void){ char b[1100]; snprintf(b,sizeof b,"%s/Resources/",g_appdir); return SDLF(char*,SDL_strdup,(const char*))(b); }
static int s_wminfo(void *w,void *i){ return 0; }
struct DF_ { unsigned char *p; int r,w; short fl,fi; char pad[128]; FILE *f; };
static void *s_rwfp(struct DF_ *f,int c){ return SDLF(void*,SDL_RWFromFP,(FILE*,int))(f->f,c); }
extern void *s_wrapf(FILE*);
extern const char *tl_path(const char*,char*,size_t);
static void *s_rwfile(const char *n,const char *m){ char pb[4200]; void *r=SDLF(void*,SDL_RWFromFile,(const char*,const char*))(tl_path(n,pb,sizeof pb),m); if(getenv("TL2_FILES")) tl_logf("SDL file %s -> %d\n",n,r!=0); return r; }
static int s_msgbox(unsigned f,const char *t,const char *m,void *w){ fprintf(stderr,"MESSAGE: %s: %s\n",t,m); if(getenv("TL2_NOBOX")) return 0; return SDLF(int,SDL_ShowSimpleMessageBox,(unsigned,const char*,const char*,void*))(f,t,m,w); }
static int s_msgbox2(const struct { unsigned f; void *w; const char *t,*m; int n; const struct { unsigned f; int id; const char *t; } *b; void *c; } *d,int *id){ fprintf(stderr,"MESSAGE: %s: %s",d->t,d->m); for(int i=0;i<d->n;i++) fprintf(stderr," [%d %s]",d->b[i].id,d->b[i].t); fputc('\n',stderr); if(getenv("TL2_NOBOX")){ if(id) *id=atoi(getenv("TL2_NOBOX")); return 0; } return SDLF(int,SDL_ShowMessageBox,(const void*,int*))(d,id); }
static void *s_metal(void *w,int *a,int *b){ SDLF(void,SDL_GL_GetDrawableSize,(void*,int*,int*))(w,a,b); return 0; }
static void *s_getproc(const char *n){ return gl_lookup(n); }
#include <time.h>
extern void tl_prof_frame(double,double,double);
static double mono(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }
static void pace(double wait){ static double last,t0,worst,w; static int n,slow; double x=mono(); if(!last){ last=t0=x; return; } double d=x-last; tl_prof_frame(last,x,wait); last=mono(); n++; w+=wait; if(d>worst) worst=d; if(d>1/30.) slow++;
    if(x-t0>=10){ time_t c=time(0); struct tm l; localtime_r(&c,&l); fprintf(stderr,"speed %02d:%02d:%02d %.0f fps, longest frame %.0f ms, %d of %d over 33 ms, display %.1f ms a frame\n",l.tm_hour,l.tm_min,l.tm_sec,n/(x-t0),worst*1000,slow,n,w/n*1000); t0=x; n=slow=0; worst=w=0; { extern void tl_hooks_stats(void); tl_hooks_stats(); } } }
static void s_swap(void *w){ static int n,every=-1; if(every<0) every=getenv("TL2_SHOT")?atoi(getenv("TL2_SHOT")):0; n++;
    { extern void tl_runq(void),tl_online(void); tl_runq(); if(n<900) tl_online(); } static int shots; if(every&&n%every==0&&shots++<12){ int x,y; SDLF(void,SDL_GL_GetDrawableSize,(void*,int*,int*))(w,&x,&y); unsigned char *b=malloc(x*y*3); ((void(*)(int,int))gl_raw("glPixelStorei"))(0xd05,1); ((void(*)(int,int,int,int,int,int,void*))gl_raw("glReadPixels"))(0,0,x,y,0x1907,0x1401,b); char f[256]; snprintf(f,sizeof f,"%s/f%05d.ppm",getenv("TL2_SHOTDIR")?:"/tmp",n); FILE*o=fopen(f,"wb"); if(o){ fprintf(o,"P6 %d %d 255\n",x,y); for(int i=y-1;i>=0;i--) fwrite(b+i*x*3,3,x,o); fclose(o);} free(b); tl_logf("picture %d\n",n); }
    double a=mono(); static void (*sw)(void*); if(!sw) sw=SDLF(void,SDL_GL_SwapWindow,(void*)); sw(w); pace(mono()-a); }
extern int v_SDL_Log(),v_curl_easy_setopt(),v_curl_easy_getinfo();
/* zlib's uncompress() through libdeflate when it is installed: the same result, two to three times as fast */
static int s_uncompress(unsigned char *d,unsigned long *dn,const unsigned char *s,unsigned long sn){ static int tried; static void *(*mk)(void); static int (*un)(void*,const void*,size_t,void*,size_t,size_t*); static __thread void *z;
    if(!tried){ void *h=getenv("TL2_NOHOOKS")?0:dlopen("libdeflate.so.0",RTLD_NOW|RTLD_LOCAL); if(h){ mk=dlsym(h,"libdeflate_alloc_decompressor"); un=dlsym(h,"libdeflate_zlib_decompress"); } fprintf(stderr,"unpacking with %s\n",mk&&un?"libdeflate":"zlib"); tried=1; }
    size_t got=0; if(mk&&un){ if(!z) z=mk(); if(z&&!un(z,s,sn,d,*dn,&got)){ *dn=got; return 0; } }
    static int (*o)(void*,unsigned long*,const void*,unsigned long); if(!o) o=dlsym(media_lib(2),"uncompress"); return o?o(d,dn,s,sn):-6; }
static const struct { const char *n; void *p; } sdlw[]={{"_SDL_GetBasePath",s_basepath},{"_SDL_GetWindowWMInfo",s_wminfo},{"_SDL_RWFromFP",s_rwfp},{"_SDL_RWFromFile",s_rwfile},{"_SDL_ShowSimpleMessageBox",s_msgbox},{"_SDL_ShowMessageBox",s_msgbox2},{"_SDL_Metal_GetDrawableSize",s_metal},{"_SDL_GL_GetProcAddress",s_getproc},{"_SDL_GL_SwapWindow",s_swap},{"_SDL_Log",v_SDL_Log},{"_curl_easy_setopt",v_curl_easy_setopt},{"_curl_easy_getinfo",v_curl_easy_getinfo},{"_uncompress",s_uncompress},{0,0}};
extern void *net_lookup(const char*),*steam_lookup(const char*), *audio_lookup(const char*);
void *media_lookup(const char *lib, const char *n){
    void *p=steam_lookup(n); if(p) return p; if((p=net_lookup(n))) return p; if((p=audio_lookup(n))) return p; for(int i=0;sdlw[i].n;i++) if(!strcmp(sdlw[i].n,n)) return sdlw[i].p;
    if(strstr(lib,"OpenGL")||!strncmp(n,"_gl",3)) return gl_lookup(n+1);
    if(!*lib){ void *h=media_lib(!strncmp(n,"_SDL_",5)?0:!strncmp(n,"_curl_",6)?4:2); return h?dlsym(h,n+1):0; }   /* no library named: test programs */
    for(int i=0;i<5;i++) if(strstr(lib,libs[i].k)) return media_lib(i)?dlsym(media_lib(i),n+1):0;
    return 0; }
int i_curl_easy_getinfo(void*c,int o,void**a){ static int (*f)(void*,int,...); if(!f) f=dlsym(media_lib(4),"curl_easy_getinfo"); return f?f(c,o,a[0]):4; }
int i_curl_easy_setopt(void*c,int o,long*a){ static int (*f)(void*,int,...); if(!f) f=dlsym(media_lib(4),"curl_easy_setopt"); return f?f(c,o,a[0]):4; }
int i_snprintf(char*,size_t,const char*,void*); int i_sscanf(const char*,const char*,void*);
int i_SDL_Log(const char*f,void*p){ char b[4096]; i_snprintf(b,sizeof b,f,p); fprintf(stderr,"SDL_Log: %s\n",b); return 0; } int i_SDL_LogError(int c,const char*f,void*p){ return i_SDL_Log(f,p); } int i_SDL_SetError(const char*f,void*p){ return -1; }
int i_SDL_snprintf(char*b,size_t n,const char*f,void*p){ return i_snprintf(b,n,f,p); } int i_SDL_sscanf(const char*s,const char*f,void*p){ return i_sscanf(s,f,p); }
