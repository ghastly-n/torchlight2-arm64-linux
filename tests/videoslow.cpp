// Runs the game's own movie function at a chosen speed (MS = milliseconds for each frame) and shows how far the picture is behind. Its drawing is switched off.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <unistd.h>
#include <time.h>
#include <sys/mman.h>
static double now(){ timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }
#define F(h,r,n,a) ((r(*)a)dlsym(h,n))
static void off(void*g,const char*n){ unsigned*p=(unsigned*)dlsym(g,n); void*a=(void*)((size_t)p&~0x3fffull); mprotect(a,0x4000,PROT_READ|PROT_WRITE); *p=0xd65f03c0; mprotect(a,0x4000,PROT_READ|PROT_EXEC); }
int main(){ setvbuf(stdout,0,_IONBF,0); void*g=dlopen("Torchlight2",2),*b=dlopen("libBink.dylib",2); off(g,"_ZN18CBinkMovieInternal11uploadFrameEv"); off(g,"_ZN18CBinkMovieInternal4drawEff");
 char*v=F(b,char*,"BinkOpen",(const char*,unsigned))(getenv("VID"),0x4000); if(!v){ puts("no video"); return 1; } F(b,void,"BinkSetVideoOnOff",(void*,int))(v,0); F(b,void,"BinkGoto",(void*,unsigned,int))(v,2,0); F(b,int,"BinkDoFrameAsync",(void*,unsigned,unsigned))(v,0,1);
 void*in[8]={v}; char m[256]={0}; *(void***)(m+0x10)=in; *(float*)(m+0x24)=1920; *(float*)(m+0x28)=1080; m[0x2d]=1; int ms=atoi(getenv("MS")); double t0=now(),e=0; unsigned N=*(unsigned*)(v+8); 
 while(now()-t0<45){ F(g,void,"_ZN10CBinkMovie15updateAndRenderEv",(void*))(m); if(*(unsigned*)(m+0x20)>=N-1&&!e){ e=now()-t0; break; } usleep(ms*1000); }
 printf("RESULT %d ms a frame: reached the end after %.2f s, the video is %.2f s long\n",ms,e,N*(double)*(unsigned*)(v+0x18)/ *(unsigned*)(v+0x14)); return 0; }
