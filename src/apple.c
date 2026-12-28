/* Small stand-ins for the parts of CoreFoundation and Objective-C the game uses. Objects are never freed. */
#define _GNU_SOURCE
#include "macho.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/random.h>
#include <langinfo.h>
typedef struct Obj { void *isa; uint64_t flags; char *s; uint64_t n; } Obj;     /* same layout as a constant CFString */
void *cls_string[4]; static void *k_arr[4],*k_url[4],*k_bundle[4],*k_num[4],*k_misc[4];
static struct { char name[56]; void *isa; void *pad[3]; } cls[128]; static int ncls;
extern int d_msgSend(); int tl_restart;  /* the game asked to be started again: play.sh does it on exit code 42 */
static Obj *mk(void *k,const char *s,uint64_t n){ Obj *o=calloc(1,sizeof *o); o->isa=k; o->flags=0x7c8; o->s=(char*)s; o->n=n; return o; }
Obj *tl_strn(const char *s,size_t n){ return mk(cls_string,strndup(s,n),n); } Obj *tl_str(const char *s){ return s?tl_strn(s,strlen(s)):0; }
static char *cs(void *o){ Obj *x=o; if(!x) return 0; if(x->isa==cls_string&&(x->flags&0x10)){ /* UTF-16 constant */ uint16_t *w=(void*)x->s; char *b=calloc(1,x->n*3+1),*p=b; for(uint64_t i=0;i<x->n;i++){ int c=w[i]; if(c<128)*p++=c; else if(c<0x800){ *p++=0xc0|c>>6; *p++=0x80|(c&63);} else { *p++=0xe0|c>>12; *p++=0x80|(c>>6&63); *p++=0x80|(c&63);} } return b; } return x->s; }
static Obj *arr(int n,void **v){ Obj *o=mk(k_arr,0,n); o->s=malloc(n*8+8); memcpy(o->s,v,n*8); return o; }
static Obj *resurl(void){ char b[1100]; snprintf(b,sizeof b,"%s/Resources",g_appdir); return mk(k_url,strdup(b),strlen(b)); }
static Obj *bundleurl(void){ char b[1100]; snprintf(b,sizeof b,"%s",g_appdir); char *c=strrchr(b,'/'); if(c) *c=0; return mk(k_url,strdup(b),strlen(b)); }
static Obj *mainb(void){ static Obj *b; if(!b) b=mk(k_bundle,"main",4); return b; }
#define IS(x) (!strcmp(sel,x))
void *tl_msg(void *self, const char *sel, void *a, void *b, void *c, void *d, double *fr, void **st){
    if(!self) return 0; const char *cn=0; for(int i=0;i<ncls;i++) if(self==&cls[i].isa) cn=cls[i].name; Obj *o=self;
    static const char *seen[512]; static int ns; int k=0; for(;k<ns;k++) if(seen[k]==sel) break; if(k==ns&&ns<512){ seen[ns++]=sel; tl_logf("objc: [%s %s]\n",cn?cn:"obj",sel); }
    if(IS("retain")||IS("autorelease")||IS("copy")||IS("self")||IS("init")) return self; if(IS("release")||IS("drain")) return 0;
    if(cn){
        if(!strcmp(cn,"NSBundle")&&IS("mainBundle")) return mainb();
        if(!strcmp(cn,"NSString")){ if(IS("stringWithUTF8String:")) return tl_str((char*)a); if(IS("stringWithFormat:")){ extern int i_snprintf(char*,size_t,const char*,void*); char f[4096],t[8192]; char *s=cs(a); int j=0,q=0; void *va[16]; memcpy(va,st,sizeof va); for(char*p=s;*p&&j<4000;p++){ if(*p=='%'&&p[1]=='@'){ f[j++]='%'; f[j++]='s'; va[q]=cs(va[q]); q++; p++; } else { if(*p=='%'&&p[1]!='%') q++; f[j++]=*p; } } f[j]=0; i_snprintf(t,sizeof t,f,va); return tl_str(t); } if(IS("alloc")) return mk(cls_string,"",0); }
        if(!strcmp(cn,"NSFileManager")||!strcmp(cn,"NSProcessInfo")||!strcmp(cn,"NSAutoreleasePool")) { static Obj *m; if(!m) m=mk(k_misc,"",0); return m; }
        if(!strcmp(cn,"NSURL")&&IS("fileURLWithPath:")) return mk(k_url,strdup(cs(a)),strlen(cs(a)));
        if((!strcmp(cn,"NSArray")||!strcmp(cn,"NSMutableArray"))&&(IS("array")||IS("arrayWithCapacity:"))) return arr(0,(void*[]){0});
        if(!strcmp(cn,"NSTask")&&IS("launchedTaskWithLaunchPath:arguments:")){ extern int tl_restart; Obj *l=b; fprintf(stderr,"restart requested: %s",cs(a)); for(uint64_t i=0;l&&i<l->n;i++) fprintf(stderr," %s",cs(((void**)l->s)[i])); fputc('\n',stderr); tl_restart=1; return mk(k_misc,"",0); }
        return 0; }
    if(o->isa==k_bundle){ char t[1200]; if(IS("resourcePath")) return tl_str(resurl()->s); if(IS("bundlePath")) return tl_str(bundleurl()->s); if(IS("executablePath")){ snprintf(t,sizeof t,"%s/MacOS/Torchlight2",g_appdir); return tl_str(t); } if(IS("bundleIdentifier")) return tl_str("com.RunicGames.Torchlight2"); if(IS("pathForAuxiliaryExecutable:")){ snprintf(t,sizeof t,"%s/MacOS/%s",g_appdir,cs(a)); return tl_str(t); }
        if(IS("objectForInfoDictionaryKey:")){ const char *key=cs(a); char p[1100]; snprintf(p,sizeof p,"%s/Info.plist",g_appdir); FILE*f=fopen(p,"r"); if(!f) return 0; static char x[65536]; x[fread(x,1,65535,f)]=0; fclose(f); char w[256]; snprintf(w,sizeof w,"<key>%s</key>",key); char *q=strstr(x,w); if(!q||!(q=strstr(q,"<string>"))) return 0; q+=8; char *e=strchr(q,'<'); return tl_strn(q,e-q); } return 0; }
    if(o->isa==cls_string){ char *s=cs(o); char t[8192]; if(IS("UTF8String")) return s; if(IS("length")) return (void*)strlen(s); if(IS("isEqualToString:")) return (void*)(uintptr_t)(a&&!strcmp(s,cs(a))); if(IS("hasPrefix:")) return (void*)(uintptr_t)(!strncmp(s,cs(a),strlen(cs(a)))); if(IS("isAbsolutePath")) return (void*)(uintptr_t)(*s=='/');
        if(IS("lastPathComponent")){ char*p=strrchr(s,'/'); return tl_str(p?p+1:s); } if(IS("pathExtension")){ char*p=strrchr(s,'.'); return tl_str(p?p+1:""); } if(IS("stringByDeletingLastPathComponent")){ char*p=strrchr(s,'/'); return tl_strn(s,p?p-s:0); } if(IS("stringByAppendingPathComponent:")){ snprintf(t,sizeof t,"%s/%s",s,cs(a)); return tl_str(t); } if(IS("stringByAppendingString:")){ snprintf(t,sizeof t,"%s%s",s,cs(a)); return tl_str(t); } if(IS("substringFromIndex:")) return tl_str(s+(uintptr_t)a);
        if(IS("lengthOfBytesUsingEncoding:")) return (void*)strlen(s); if(IS("description")) return o; return 0; }
    if(o->isa==k_arr){ void **v=(void**)o->s; if(IS("count")) return (void*)o->n; if(IS("addObject:")){ o->s=realloc(o->s,(o->n+1)*8); ((void**)o->s)[o->n++]=a; return 0; } if(IS("objectAtIndexedSubscript:")||IS("objectAtIndex:")) return (uintptr_t)a<o->n?v[(uintptr_t)a]:0; if(IS("countByEnumeratingWithState:objects:count:")){ uint64_t *s=a; if(s[0]) return 0; s[0]=1; s[1]=(uint64_t)v; s[2]=(uint64_t)&o->n; return (void*)o->n; } return 0; }
    if(o->isa==k_misc){ if(IS("fileExistsAtPath:")){ struct stat x; return (void*)(uintptr_t)(!stat(cs(a),&x)); } if(IS("systemUptime")){ struct timespec x; clock_gettime(CLOCK_MONOTONIC,&x); *fr=x.tv_sec+x.tv_nsec/1e9; } return 0; }
    return 0; }
static void *same(void *o){ return o; } static void *nul(void){ return 0; } static void store(void **p, void *v){ *p=v; }
static void *allocobj(void *c){ return tl_msg(c,"alloc",0,0,0,0,(double[1]){0},0); }
/* CoreFoundation */
static double cfnow(void){ struct timespec t; clock_gettime(CLOCK_REALTIME,&t); return t.tv_sec-978307200.0+t.tv_nsec/1e9; }
static long acount(Obj*a){ return a?a->n:0; } static void *aget(Obj*a,long i){ return a?((void**)a->s)[i]:0; }
static Obj *cfbundleurl(void*b){ return bundleurl(); } static Obj *cfres(void*b,void*n,void*t,void*d){ char x[1200]; struct stat s; snprintf(x,sizeof x,"%s/Resources/%s%s%s%s%s",g_appdir,d?cs(d):"",d?"/":"",cs(n),t?".":"",t?cs(t):""); return stat(x,&s)?0:mk(k_url,strdup(x),strlen(x)); }
static Obj *urlpath(Obj*u,long st){ return u?tl_str(u->s):0; } static Obj *langs(void){ const char *l=getenv("LANG"); char b[16]="en-US"; if(l&&strlen(l)>=5&&l[2]=='_'){ snprintf(b,6,"%s",l); b[2]='-'; } void *v[1]={tl_str(b)}; return arr(1,v); }
static Obj *cscstr(void*a,const char*s,uint32_t e){ return tl_str(s); } static Obj *cschars(void*a,const uint16_t*w,long n){ Obj t={cls_string,0x7d0,(char*)w,n}; return tl_str(cs(&t)); }
static uint8_t getc_(Obj*o,char*b,long n,uint32_t e){ char *s=cs(o); if(!s||(long)strlen(s)>=n) return 0; strcpy(b,s); return 1; } static long clen(Obj*o){ char*s=cs(o); long n=0; for(;*s;s++) if((*s&0xc0)!=0x80) n++; return n; } static uint8_t hassuf(Obj*o,Obj*x){ char*s=cs(o),*t=cs(x); size_t a=strlen(s),b=strlen(t); return a>=b&&!strcmp(s+a-b,t); }
static Obj *uuid(void*a){ uint8_t *b=malloc(16); getrandom(b,16,0); b[6]=(b[6]&15)|64; b[8]=(b[8]&63)|128; return mk(k_misc,(char*)b,16); }
typedef struct { uint64_t a,b; } U16; static U16 uuidb(Obj*u){ U16 r; memcpy(&r,u->s,16); return r; }
static Obj *uuids(void*a,Obj*u){ uint8_t*b=(void*)u->s; char s[40]; snprintf(s,40,"%02X%02X%02X%02X-%02X%02X-%02X%02X-%02X%02X-%02X%02X%02X%02X%02X%02X",b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7],b[8],b[9],b[10],b[11],b[12],b[13],b[14],b[15]); return tl_str(s); }
static Obj *homed(void){ return tl_str(getenv("HOME")); }
static void *glb(Obj*id){ return mk(k_bundle,"lib",3); } extern void *gl_lookup(const char*); static void *bfn(void*b,Obj*n){ return gl_lookup(cs(n)); } static uint8_t yes(void){ return 1; }
static void *nullp; static double appkitv=2575; static void *kstr[2];
static struct { const char *n; void *p; } t[]={{"_objc_msgSend",d_msgSend},{"_objc_retain",same},{"_objc_autorelease",same},{"_objc_autoreleaseReturnValue",same},{"_objc_retainAutorelease",same},{"_objc_retainAutoreleaseReturnValue",same},{"_objc_retainAutoreleasedReturnValue",same},{"_objc_unsafeClaimAutoreleasedReturnValue",same},{"_objc_retainBlock",same},{"_objc_release",nul},{"_objc_autoreleasePoolPush",nul},{"_objc_autoreleasePoolPop",nul},{"_objc_storeStrong",store},{"_objc_alloc",allocobj},{"_objc_alloc_init",allocobj},{"_objc_opt_class",nul},{"_objc_opt_isKindOfClass",nul},{"_objc_enumerationMutation",nul},{"___CFConstantStringClassReference",cls_string},
 {"_CFAbsoluteTimeGetCurrent",cfnow},{"_CFArrayGetCount",acount},{"_CFArrayGetValueAtIndex",aget},{"_CFBundleGetMainBundle",mainb},{"_CFBundleCopyBundleURL",cfbundleurl},{"_CFBundleCopyResourceURL",cfres},{"_CFBundleGetBundleWithIdentifier",glb},{"_CFBundleCreate",glb},{"_CFBundleLoadExecutable",yes},{"_CFBundleGetFunctionPointerForName",bfn},{"_CFURLCopyFileSystemPath",urlpath},{"_CFLocaleCopyPreferredLanguages",langs},{"_CFLocaleCreate",uuid},{"_CFRelease",nul},{"_CFStringCreateWithCString",cscstr},{"_CFStringCreateWithCharacters",cschars},{"_CFStringCreateWithCharactersNoCopy",cschars},{"_CFStringGetCString",getc_},{"_CFStringGetLength",clen},{"_CFStringHasSuffix",hassuf},{"_CFStringIsHyphenationAvailableForLocale",nul},{"_CFUUIDCreate",uuid},{"_CFUUIDCreateString",uuids},{"_CFUUIDGetUUIDBytes",uuidb},{"_NSHomeDirectory",homed},{"_NSAppKitVersionNumber",&appkitv},{"_kCFAllocatorDefault",&nullp},{"_kCFAllocatorNull",&nullp},{0,0}};
void *apple_lookup(const char *n){ for(int i=0;t[i].n;i++) if(!strcmp(t[i].n,n)) return t[i].p;
    if(!strncmp(n,"_OBJC_CLASS_$_",14)){ for(int i=0;i<ncls;i++) if(!strcmp(cls[i].name,n+14)) return &cls[i].isa; snprintf(cls[ncls].name,56,"%s",n+14); return &cls[ncls++].isa; }
    if(!strncmp(n,"_kCF",4)||!strncmp(n,"_kCV",4)||!strncmp(n,"_GCHaptics",10)||!strncmp(n,"_GCProduct",10)||!strncmp(n,"_CHHaptic",9)||!strncmp(n,"_GCController",13)||!strncmp(n,"_AVMedia",8)||!strncmp(n,"_NSDefault",10)||!strncmp(n,"_kCMTimeZero",12)){ void **p=calloc(4,8); if(n[2]!='C'||n[3]!='M') p[0]=tl_str(n+1); return p; }
    return 0; }
