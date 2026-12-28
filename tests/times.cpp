#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <sys/select.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#define T(n,c) printf("%-20s %s\n",n,(c)?"ok":"FAIL")
int main(){ int f=open("/tmp/vt",O_CREAT|O_RDWR|O_TRUNC,0644); timeval t[2]; memset(t,0xAB,sizeof t); t[0].tv_sec=1000; t[0].tv_usec=5; t[1].tv_sec=2000; t[1].tv_usec=250000; struct stat s; T("futimes",futimes(f,t)==0); fstat(f,&s); T("time kept",s.st_mtimespec.tv_sec==2000&&s.st_mtimespec.tv_nsec==250000000); T("utimes",utimes("/tmp/vt",t)==0); timeval w; memset(&w,0xAB,sizeof w); w.tv_sec=0; w.tv_usec=1000; T("select",select(0,0,0,0,&w)==0); int k=socket(AF_INET,SOCK_DGRAM,0); T("timeout option",setsockopt(k,SOL_SOCKET,SO_RCVTIMEO,&w,sizeof w)==0); T("rename",rename("/tmp/vt","/tmp/VT2")==0); T("fsync dir",fsync(open("/tmp",O_RDONLY))==0); unlink("/tmp/VT2"); return 0; }
