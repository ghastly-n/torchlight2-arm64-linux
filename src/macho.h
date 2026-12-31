#pragma once
#include <stdint.h>
#include <stddef.h>
typedef struct { const char *name; uintptr_t addr; uint8_t weak; } Sym;
typedef struct Image {
    char name[64], path[1024];
    uint8_t *base; intptr_t slide; uint64_t size, vmbase;
    Sym *hash; uint32_t hmask;                 /* exported symbols */
    Sym *all; uint32_t nall;                   /* every function, sorted, for traces */
    struct { char seg[17], sect[17]; uint64_t addr, size; uint32_t flags; } *sects; int nsects;
    struct { uint64_t addr, size; } segs[16]; int nsegs;
    char *deps[64]; int ndeps;
    uint64_t entry, tlv_start, tlv_size, tlv_align; uint64_t tlv_filesz;
    unsigned tlv_key; int initialised;
    uint8_t *file; size_t filesz;
} Image;
extern Image *g_img[64]; extern int g_nimg;
Image *macho_load(const char *path);           /* load + link with dependencies */
void   macho_init(Image *im, int argc, char **argv, char **envp);
void  *macho_sym(Image *im, const char *name); /* name with leading underscore */
Image *macho_find(const void *addr);
const char *macho_name(const void *addr, long *off);
void  *shim_lookup(const char *lib, const char *name);  /* shims.c */
void tl_hooks(Image *im);                      /* hooks.c */
extern char g_appdir[1024]; extern int tl_log_on;
void tl_logf(const char *f, ...) __attribute__((format(printf,1,2)));
