/* macOS ignores upper/lower case in file names: find the file that is meant. */
#define _GNU_SOURCE
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <errno.h>
/* returns path itself when it exists or nothing matches, else buf with the names as they are on disk */
const char *tl_path(const char *path, char *buf, size_t n){
    if(!path||!*path) return path; int e=errno; if(!access(path,F_OK)) { errno=e; return path; }
    size_t L=strlen(path); if(L+2>=n||L>4000) return path;
    char *o=buf; const char *p=path; int changed=0; if(*p=='/'){ *o++='/'; while(*p=='/') p++; } *o=0;
    while(*p){ size_t k=strcspn(p,"/"); char *base=o; memcpy(o,p,k); o[k]=0;
        if(access(buf,F_OK)){ char want[1024]; if(k>=sizeof want) return path; memcpy(want,p,k); want[k]=0; char save=*base; *base=0; DIR *d=opendir(buf[0]?buf:"."); *base=save; int hit=0; struct dirent *x;
            if(d){ while((x=readdir(d))) if(!strcasecmp(x->d_name,want)){ strcpy(base,x->d_name); hit=1; changed=1; break; } closedir(d); }
            if(!hit){ /* a new name: keep the rest as given */ strcpy(base,p); errno=e; return changed?buf:path; } }
        o=base+strlen(base); p+=k; while(*p=='/') p++; if(*p){ *o++='/'; *o=0; } }
    errno=e; return buf; }
