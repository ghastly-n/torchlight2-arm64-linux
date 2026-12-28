// uncompress() must give exactly what zlib gives, for good and for damaged data.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
extern "C" { int uncompress(unsigned char*,unsigned long*,const unsigned char*,unsigned long); int compress(unsigned char*,unsigned long*,const unsigned char*,unsigned long); }
int main(){ int bad=0; unsigned s=1; for(int k=0;k<300;k++){ unsigned long n=rand()%300000,cn=n+n/100+64,o=n+(k%3?0:1000); unsigned char*a=(unsigned char*)malloc(n+1),*c=(unsigned char*)malloc(cn),*b=(unsigned char*)malloc(o+1); for(unsigned long i=0;i<n;i++) a[i]=(i>64&&rand()%4)?a[i-1-rand()%64]:rand(); compress(c,&cn,a,n); int r=uncompress(b,&o,c,cn); if(r||o!=n||memcmp(a,b,n)) bad++; if(n>1000){ o=n/2; if(uncompress(b,&o,c,cn)!=-5) bad++; c[cn/2]^=0x55; c[cn/2+1]^=0xff; o=n; if(uncompress(b,&o,c,cn)==0&&!memcmp(a,b,n)) bad++; o=n; if(uncompress(b,&o,c,cn/3)==0) bad++; } free(a); free(b); free(c); } printf("%-30s %s\n","300 blocks",bad?"FAIL":"ok"); return 0; }
