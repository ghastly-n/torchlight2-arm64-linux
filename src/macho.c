/* Loads arm64 Mach-O images into a Linux process and links them. */
#define _GNU_SOURCE
#include "macho.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
Image *g_img[64]; int g_nimg; char g_appdir[1024]; int tl_log_on = 1; /* not "g_log": GLib has a function of that name, and used this instead */
void tl_logf(const char *f, ...){ if(!tl_log_on) return; va_list a; va_start(a,f); vfprintf(stderr,f,a); va_end(a); }
#define die(...) do{ fprintf(stderr,"loader: " __VA_ARGS__); fputc('\n',stderr); exit(70);}while(0)
struct mh { uint32_t magic, cpu, sub, type, ncmds, szcmds, flags, res; };
struct lc { uint32_t cmd, size; };
struct seg { uint32_t cmd, size; char name[16]; uint64_t vmaddr, vmsize, fileoff, filesize; int32_t maxp, initp; uint32_t nsects, flags; };
struct sect { char sect[16], seg[16]; uint64_t addr, size; uint32_t off, align, reloff, nreloc, flags, r1, r2, r3; };
struct nlist { uint32_t strx; uint8_t type, sect; uint16_t desc; uint64_t value; };
struct symtab { uint32_t cmd, size, symoff, nsyms, stroff, strsize; };
struct ledata { uint32_t cmd, size, off, sz; };
struct dyinfo { uint32_t cmd, size, rebase, rebasesz, bind, bindsz, weak, weaksz, lazy, lazysz, exp, expsz; };

static uint32_t H(const char *s){ uint32_t h=5381; while(*s) h=h*33^(uint8_t)*s++; return h; }
void *macho_sym(Image *im, const char *n){
    if(!im->hash) return 0;
    for(uint32_t i=H(n)&im->hmask; im->hash[i].name; i=(i+1)&im->hmask) if(!strcmp(im->hash[i].name,n)) return (void*)im->hash[i].addr;
    return 0;
}
Image *macho_find(const void *p){
    for(int i=0;i<g_nimg;i++) if((uint8_t*)p>=g_img[i]->base && (uint8_t*)p<g_img[i]->base+g_img[i]->size) return g_img[i];
    return 0;
}
static int cmpsym(const void*a,const void*b){ uintptr_t x=((Sym*)a)->addr,y=((Sym*)b)->addr; return x<y?-1:x>y; }
const char *macho_name(const void *p, long *off){
    Image *im=macho_find(p); if(!im||!im->nall) return 0;
    uint32_t lo=0,hi=im->nall; while(hi-lo>1){ uint32_t m=(lo+hi)/2; if(im->all[m].addr<=(uintptr_t)p) lo=m; else hi=m; }
    if(off) *off=(uintptr_t)p-im->all[lo].addr; return im->all[lo].name;
}
/* a function nobody provides yet: says its name once when called and returns 0 */
extern void tl_missing_entry(void);
static uint8_t *mpage; static int mused;
static struct { const char *n; void *p; } mtab[2048]; static int nm;
static void *missing(const char *lib, const char *name){
    for(int i=0;i<nm;i++) if(!strcmp(mtab[i].n,name)) return mtab[i].p;
    if(!mpage || mused+32>65536){ mpage=mmap(0,65536,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANONYMOUS,-1,0); mused=0; }
    uint32_t *c=(uint32_t*)(mpage+mused); mused+=32;
    c[0]=0x58000090; /* ldr x16,[pc+16] */ c[1]=0x580000b1; /* ldr x17,[pc+20] */ c[2]=0xd61f0220; /* br x17 */ c[3]=0xd503201f;
    char *n=strdup(name); ((uint64_t*)c)[2]=(uint64_t)n; ((uint64_t*)c)[3]=(uint64_t)tl_missing_entry;
    __builtin___clear_cache((char*)c,(char*)c+32);
    mtab[nm].n=n; mtab[nm++].p=c; tl_logf("missing: %s (%s)\n",name,lib);
    return c;
}
static const char *base_name(const char *p){ const char *s=strrchr(p,'/'); return s?s+1:p; }
static Image *loaded(const char *n){ for(int i=0;i<g_nimg;i++) if(!strcmp(g_img[i]->name,n)) return g_img[i]; return 0; }
static Image *load_one(const char *path);
static void link_one(Image *im);
static int find_file(const char *dep, char *out, size_t n){
    const char *b=base_name(dep); struct stat st;
    const char *dirs[]={getenv("TL2_LIBS"),g_appdir[0]?g_appdir:0,"."};
    const char *sub[]={"","Frameworks/","MacOS/"};
    if(dep[0]=='/' && !strstr(dep,"libc++")) { if(!stat(dep,&st)){ snprintf(out,n,"%s",dep); return 1;} if(!strncmp(dep,"/usr/lib",8)||!strncmp(dep,"/System",7)) return 0; }
    for(int i=0;i<3;i++) if(dirs[i]) for(int j=0;j<3;j++){ snprintf(out,n,"%s/%s%s",dirs[i],sub[j],b); if(!stat(out,&st)&&S_ISREG(st.st_mode)) return 1; }
    return 0;
}
/* libraries replaced by Linux ones instead of being loaded */
static int replaced(const char *b){ static const char *r[]={"libSDL2.dylib","libsteam_api.dylib",0}; if(getenv("TL2_KEEPSTEAM")&&!strcmp(b,"libsteam_api.dylib")) return 0; for(int i=0;r[i];i++) if(!strcmp(b,r[i])) return 1; return 0; }
static Image *load_dep(const char *dep){
    const char *b=base_name(dep); Image *i=loaded(b); if(i) return i; if(replaced(b)) return 0;
    char p[2048]; if(!find_file(dep,p,sizeof p)) return 0; return load_one(p);
}
static Image *load_one(const char *path){
    int fd=open(path,O_RDONLY); if(fd<0) return 0; struct stat st; fstat(fd,&st);
    uint8_t *f=mmap(0,st.st_size,PROT_READ,MAP_PRIVATE,fd,0); if(f==MAP_FAILED) die("mmap %s",path);
    size_t off=0;
    if(*(uint32_t*)f==0xbebafeca){ uint32_t *w=(uint32_t*)f; int n=__builtin_bswap32(w[1]),ok=0;
        for(int i=0;i<n;i++) if(__builtin_bswap32(w[2+i*5])==0x0100000c){ off=__builtin_bswap32(w[2+i*5+2]); ok=1; } if(!ok) die("%s has no arm64 code",path); }
    f+=off; struct mh *h=(void*)f; if(h->magic!=0xfeedfacf||h->cpu!=0x0100000c) die("%s: not arm64 Mach-O",path);
    Image *im=calloc(1,sizeof *im); snprintf(im->name,sizeof im->name,"%s",base_name(path)); snprintf(im->path,sizeof im->path,"%s",path); im->file=f; im->filesz=st.st_size-off;
    uint64_t lo=~0ull,hi=0; uint8_t *p=f+sizeof *h;
    for(uint32_t i=0;i<h->ncmds;i++,p+=((struct lc*)p)->size) if(((struct lc*)p)->cmd==0x19){ struct seg*s=(void*)p; if(!strcmp(s->name,"__PAGEZERO")) continue; if(s->vmaddr<lo) lo=s->vmaddr; if(s->vmaddr+s->vmsize>hi) hi=s->vmaddr+s->vmsize; im->nsects+=s->nsects; }
    im->vmbase=lo; im->size=hi-lo;
    uint8_t *r=mmap(0,im->size+0x10000,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0); if(r==MAP_FAILED) die("no room for %s",path);
    im->base=(uint8_t*)(((uintptr_t)r+0xffff)&~0xffffull); im->slide=(intptr_t)im->base-(intptr_t)lo;
    im->sects=calloc(im->nsects,sizeof *im->sects); int ns=0; struct symtab *st_=0;
    p=f+sizeof *h;
    for(uint32_t i=0;i<h->ncmds;i++,p+=((struct lc*)p)->size) switch(((struct lc*)p)->cmd){
      case 0x19: { struct seg*s=(void*)p; if(!strcmp(s->name,"__PAGEZERO")){ im->nsegs++; break; } uint8_t *d=(uint8_t*)(s->vmaddr+im->slide);
        im->segs[im->nsegs].addr=(uint64_t)d; im->segs[im->nsegs++].size=s->vmsize;
        uint64_t fs=(s->filesize+0x3fff)&~0x3fffull; int text=(s->initp&4)!=0;
        if(mmap(d,s->vmsize,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED|MAP_NORESERVE,-1,0)==MAP_FAILED) die("segment");
        if(s->filesize){ uint64_t fo=off+s->fileoff; if(fo&0x3fff) { if(pread(fd,d,s->filesize,fo)<0) die("read"); }
            else { if(fs>s->vmsize) fs=s->vmsize; if(mmap(d,s->filesize,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_FIXED,fd,fo)==MAP_FAILED) die("map file"); if(s->filesize<s->vmsize){ uint64_t e=s->filesize; long pg=sysconf(_SC_PAGESIZE); uint64_t up=(e+pg-1)&~(uint64_t)(pg-1); if(up>s->vmsize) up=s->vmsize; memset(d+e,0,up-e); } } }
        if(text){ if(mprotect(d,s->vmsize,PROT_READ|PROT_EXEC)) die("exec"); __builtin___clear_cache((char*)d,(char*)d+s->vmsize); }
        struct sect*c=(void*)(s+1); for(uint32_t k=0;k<s->nsects;k++,ns++){ memcpy(im->sects[ns].seg,c[k].seg,16); memcpy(im->sects[ns].sect,c[k].sect,16); im->sects[ns].addr=c[k].addr+im->slide; im->sects[ns].size=c[k].size; im->sects[ns].flags=c[k].flags;
            int t=c[k].flags&0xff; if(t==0x11||t==0x12){ uint64_t a=im->sects[ns].addr,al=1ull<<c[k].align; if(!im->tlv_start) im->tlv_start=a; im->tlv_size=a+c[k].size-im->tlv_start; if(t==0x11) im->tlv_filesz=im->tlv_size; if(al>im->tlv_align) im->tlv_align=al; } }
        break; }
      case 0x2: st_=(void*)p; break;
      case 0xc: case 0x80000018: case 0x8000001f: case 0x20: if(im->ndeps<64) im->deps[im->ndeps++]=(char*)p+((uint32_t*)p)[2]; break;
      case 0x80000028: im->entry=*(uint64_t*)(p+8); break;
    }
    close(fd);
    if(st_){ struct nlist *n=(void*)(f+st_->symoff); char *str=(char*)f+st_->stroff; uint32_t ext=0; im->all=malloc((st_->nsyms+1)*sizeof(Sym));
        for(uint32_t i=0;i<st_->nsyms;i++){ if(n[i].type&0xe0) continue; if((n[i].type&0xe)==0) continue; if((n[i].type&1)&&!(n[i].type&0x10)) ext++; }
        im->hmask=1; while(im->hmask<ext*2+2) im->hmask<<=1; im->hash=calloc(im->hmask,sizeof(Sym)); im->hmask--;
        for(uint32_t i=0;i<st_->nsyms;i++){ if(n[i].type&0xe0) continue; int ty=n[i].type&0xe; if(ty!=0xe&&ty!=2) continue; Sym s={str+n[i].strx,ty==2?n[i].value:n[i].value+im->slide,(n[i].desc&0x80)!=0};
            if(ty==0xe) im->all[im->nall++]=s;
            if((n[i].type&1)&&!(n[i].type&0x10)){ uint32_t k=H(s.name)&im->hmask; while(im->hash[k].name) k=(k+1)&im->hmask; im->hash[k]=s; } }
        qsort(im->all,im->nall,sizeof(Sym),cmpsym); }
    g_img[g_nimg++]=im;
    for(int i=0;i<im->ndeps;i++) load_dep(im->deps[i]);
    return im;
}
static uintptr_t resolve(Image *im, int ord, const char *name, int weakimp){
    void *a=0; const char *lib="?";
    if(ord>0 && ord<=im->ndeps){ lib=base_name(im->deps[ord-1]); Image *d=loaded(lib); if(d) a=macho_sym(d,name); if(!a) a=shim_lookup(lib,name); }
    if(ord==0) a=macho_sym(im,name);
    if(!a) for(int i=0;i<g_nimg&&!a;i++) a=macho_sym(g_img[i],name);
    if(!a) a=shim_lookup("",name);
    if(!a) for(uint32_t i=0;i<im->nall;i++) if(!strcmp(im->all[i].name,name)){ a=(void*)im->all[i].addr; break; } /* private copy */
    { extern void *tl_override(const char*,void*); a=tl_override(name,a); }
    if(!a && weakimp) return 0;
    if(!a) a=missing(lib,name);
    return (uintptr_t)a;
}
static uint64_t uleb(uint8_t **p){ uint64_t r=0; int s=0; uint8_t b; do{ b=*(*p)++; r|=(uint64_t)(b&0x7f)<<s; s+=7; }while(b&0x80); return r; }
static int64_t sleb(uint8_t **p){ int64_t r=0; int s=0; uint8_t b; do{ b=*(*p)++; r|=(int64_t)(b&0x7f)<<s; s+=7; }while(b&0x80); if(s<64&&(b&0x40)) r|=-(1ll<<s); return r; }
static void binds(Image *im, uint8_t *p, uint8_t *e, int weak, int lazy){
    int ord=weak?-3:0, flags=0; const char *sym=""; int64_t add=0; uint64_t a=0;
    #define PUT() do{ uintptr_t v=resolve(im,ord,sym,flags&1); if(!(weak&&(v==0||!macho_find((void*)v)))) *(uint64_t*)a=v?v+add:0; }while(0)
    while(p<e){ uint8_t b=*p++; int i=b&15; switch(b&0xf0){
      case 0: if(!lazy) return; break;
      case 0x10: ord=i; break; case 0x20: ord=uleb(&p); break; case 0x30: ord=i?(int8_t)(0xf0|i):0; break;
      case 0x40: flags=i; sym=(char*)p; p+=strlen(sym)+1; break; case 0x50: break; case 0x60: add=sleb(&p); break;
      case 0x70: a=im->segs[i].addr+uleb(&p); break; case 0x80: a+=uleb(&p); break;
      case 0x90: PUT(); a+=8; break; case 0xa0: PUT(); a+=8+uleb(&p); break; case 0xb0: PUT(); a+=8+i*8; break;
      case 0xc0: { uint64_t n=uleb(&p),s=uleb(&p); while(n--){ PUT(); a+=8+s; } break; }
      default: die("%s: bind opcode %x",im->name,b); } }
}
static void rebases(Image *im, uint8_t *p, uint8_t *e){ uint64_t a=0,n,s;
    #define RB() do{ *(uint64_t*)a+=im->slide; a+=8; }while(0)
    while(p<e){ uint8_t b=*p++; int i=b&15; switch(b&0xf0){ case 0: return; case 0x10: break; case 0x20: a=im->segs[i].addr+uleb(&p); break; case 0x30: a+=uleb(&p); break; case 0x40: a+=i*8; break;
      case 0x50: while(i--) RB(); break; case 0x60: n=uleb(&p); while(n--) RB(); break; case 0x70: RB(); a+=uleb(&p); break; case 0x80: n=uleb(&p); s=uleb(&p); while(n--){ RB(); a+=s; } break; default: die("rebase op"); } } }
static void chained(Image *im, uint8_t *d){
    uint32_t *h=(uint32_t*)d; uint32_t starts=h[1],imports=h[2],syms=h[3],n=h[4],fmt=h[5]; char *str=(char*)d+syms;
    uintptr_t *v=malloc(n*8); int64_t *add=calloc(n,8);
    for(uint32_t i=0;i<n;i++){ int ord,wk; uint32_t no;
        if(fmt==1||fmt==2){ uint32_t w=*(uint32_t*)(d+imports+i*(fmt==1?4:8)); ord=(int8_t)(w&0xff); wk=(w>>8)&1; no=w>>9; if(fmt==2) add[i]=*(int32_t*)(d+imports+i*8+4); if((w&0xff)<0xf0) ord=w&0xff; }
        else { uint64_t w=*(uint64_t*)(d+imports+i*16); ord=(int16_t)(w&0xffff); wk=(w>>16)&1; no=w>>32; add[i]=*(int64_t*)(d+imports+i*16+8); }
        v[i]=resolve(im,ord,str+no,wk); }
    uint32_t *si=(uint32_t*)(d+starts);
    for(uint32_t s=0;s<si[0];s++) if(si[1+s]){ uint8_t *q=(uint8_t*)si+si[1+s]; uint16_t ps=*(uint16_t*)(q+4),pf=*(uint16_t*)(q+6); uint64_t so=*(uint64_t*)(q+8); uint16_t pc=*(uint16_t*)(q+20),*pg=(uint16_t*)(q+22);
        if(pf!=2&&pf!=6) die("%s: pointer format %d",im->name,pf);
        for(int k=0;k<pc;k++) if(pg[k]!=0xffff){ uint64_t *a=(uint64_t*)(im->base+so+(uint64_t)k*ps+pg[k]);
            for(;;){ uint64_t w=*a; uint32_t nx=(w>>51)&0xfff;
                if(w>>63){ uint32_t o=w&0xffffff; *a=v[o]?v[o]+add[o]+((w>>24)&0xff):0; }
                else { uint64_t t=w&0xfffffffffull,hi=(w>>36)&0xff; *a=(pf==6?(uint64_t)im->base+t:t+im->slide)|(hi<<56); }
                if(!nx) break; a=(uint64_t*)((uint8_t*)a+nx*4); } } }
    free(v); free(add);
}
extern void tl_tlv_thunk(void);
void *tl_tlv_get(uint64_t *d){ Image *im=(Image*)d[1]; uint8_t *b=pthread_getspecific(im->tlv_key);
    if(!b){ size_t al=im->tlv_align<16?16:im->tlv_align; if(posix_memalign((void**)&b,al,im->tlv_size+al)) abort(); memset(b,0,im->tlv_size); memcpy(b,(void*)im->tlv_start,im->tlv_filesz); pthread_setspecific(im->tlv_key,b); }
    return b+d[2]; }
static void link_one(Image *im){
    struct mh *h=(void*)im->file; uint8_t *p=im->file+sizeof *h;
    for(uint32_t i=0;i<h->ncmds;i++,p+=((struct lc*)p)->size){ uint32_t c=((struct lc*)p)->cmd;
        if(c==0x80000034) chained(im,im->file+((struct ledata*)p)->off);
        if(c==0x80000022||c==0x22){ struct dyinfo*y=(void*)p; uint8_t*f=im->file; rebases(im,f+y->rebase,f+y->rebase+y->rebasesz); binds(im,f+y->bind,f+y->bind+y->bindsz,0,0); binds(im,f+y->lazy,f+y->lazy+y->lazysz,0,1); binds(im,f+y->weak,f+y->weak+y->weaksz,1,0); } }
    for(int i=0;i<im->nsects;i++) if((im->sects[i].flags&0xff)==0x13){ if(!im->tlv_key) pthread_key_create(&im->tlv_key,0); for(uint64_t a=im->sects[i].addr;a<im->sects[i].addr+im->sects[i].size;a+=24){ uint64_t*d=(uint64_t*)a; d[0]=(uint64_t)tl_tlv_thunk; d[1]=(uint64_t)im; } }
}
/* small changes to the game itself: these functions return 0 at once */
static const struct { const char *img,*fn; } off[]={ {"Torchlight2","__ZN16ConsoleDesktopUI14playStoryMovieERKNSt3__112basic_stringIwNS0_11char_traitsIwEENS0_9allocatorIwEEEE"}, /* Apple's video player: use the game's own Bink player */ };
static void patches(Image *im){ for(unsigned i=0;i<sizeof off/sizeof *off;i++) if(!strcmp(im->name,off[i].img)){ uint32_t *p=0; for(uint32_t k=0;k<im->nall&&!p;k++) if(!strncmp(im->all[k].name,off[i].fn,strlen(off[i].fn))) p=(void*)im->all[k].addr; if(!p){ fprintf(stderr,"not found: %s\n",off[i].fn); continue; }
    uintptr_t a=(uintptr_t)p&~0x3fffull; size_t n=((uintptr_t)p+8>a+0x4000)?0x8000:0x4000; mprotect((void*)a,n,PROT_READ|PROT_WRITE); p[0]=0x52800000; p[1]=0xd65f03c0; mprotect((void*)a,n,PROT_READ|PROT_EXEC); __builtin___clear_cache((char*)p,(char*)p+8); tl_logf("changed %s\n",off[i].fn); } }
Image *macho_load(const char *path){
    Image *e=loaded(base_name(path)); if(e) return e;
    int first=g_nimg; char p[2048]; struct stat st; if(stat(path,&st)){ if(!find_file(path,p,sizeof p)) return 0; path=p; }
    Image *im=load_one(path); if(!im) return 0;
    for(int i=first;i<g_nimg;i++) { link_one(g_img[i]); patches(g_img[i]); tl_hooks(g_img[i]); }
    return im;
}
void macho_init(Image *im, int argc, char **argv, char **envp){
    if(im->initialised) return; im->initialised=1;
    for(int i=0;i<im->ndeps;i++){ Image *d=loaded(base_name(im->deps[i])); if(d) macho_init(d,argc,argv,envp); }
    char *apple[]={im->path,0}; int n=0;
    for(int i=0;i<im->nsects;i++){ int t=im->sects[i].flags&0xff;
        if(t==9) for(uint64_t a=im->sects[i].addr;a<im->sects[i].addr+im->sects[i].size;a+=8,n++) (*(void(**)(int,char**,char**,char**))a)(argc,argv,envp,apple);
        if(t==0x16) for(uint64_t a=im->sects[i].addr;a<im->sects[i].addr+im->sects[i].size;a+=4,n++) ((void(*)(int,char**,char**,char**))(im->base+*(uint32_t*)a))(argc,argv,envp,apple); }
    tl_logf("started %s: %d initialisers\n",im->name,n);
}
