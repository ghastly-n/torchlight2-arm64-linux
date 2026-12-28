// Folder lists must always show what is on disk, also when they come from memory.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/stat.h>
static int has(const char*n){ DIR*d=opendir("/tmp/tl2dir"); if(!d) return -1; int r=0; while(dirent*e=readdir(d)) if(!strcmp(e->d_name,n)) r=1; closedir(d); return r; }
#define T(n,c) printf("%-26s %s\n",n,(c)?"ok":"FAIL")
int main(){ system("rm -rf /tmp/tl2dir"); mkdir("/tmp/tl2dir",0755); close(open("/tmp/tl2dir/One",O_CREAT|O_WRONLY,0644)); T("new file",has("One")==1); T("other case",access("/tmp/TL2DIR/one",0)==0); int bad=0; for(int i=0;i<300;i++){ char n[64],p[99]; sprintf(n,"f%d",i); sprintf(p,"/tmp/tl2dir/%s",n); close(open(p,O_CREAT|O_WRONLY,0644)); if(has(n)!=1) bad++; if(i%2){ unlink(p); if(has(n)!=0) bad++; } } T("300 quick changes",!bad); sleep(4); T("kept list",has("f0")==1&&has("f1")==0); clock_t a=clock(); for(int i=0;i<2000;i++) has("f0"); printf("2000 lists %.0f ms\n",(clock()-a)*1000./CLOCKS_PER_SEC); close(open("/tmp/tl2dir/late",O_CREAT|O_WRONLY,0644)); T("change after keeping",has("late")==1); rename("/tmp/tl2dir/late","/tmp/tl2dir/later"); T("renamed",has("late")==0&&has("later")==1); DIR*x=opendir("/tmp/tl2dir"),*y=opendir("/tmp/tl2dir"); int n=0,m=0; while(readdir(x)){ n++; if(readdir(y)) m++; } closedir(x); closedir(y); T("two at once",n==m&&n>100); T("missing folder",opendir("/tmp/nope")==0); return 0; }
