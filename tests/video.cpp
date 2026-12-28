#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <dlfcn.h>
#include <time.h>
static double now(){ timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }
int main(int c,char**v){ setvbuf(stdout,0,_IONBF,0); void*h=dlopen("libBink.dylib",2);
#define F(r,n,a) ((r(*)a)dlsym(h,n))
 unsigned*b=F(unsigned*,"BinkOpen",(const char*,unsigned))(getenv("VID"),0x4000); if(!b){ printf("open failed: %s\n",F(char*,"BinkGetError",(void))()); return 1; } printf("opened %ux%u, words %u %u %u %u %u\n",b[0],b[1],b[2],b[3],b[4],b[5],b[6]); char*p=(char*)malloc(b[0]*b[1]*4); double t=now(); int n=0; F(int,"BinkGoto",(void*,unsigned,int))(b,2,0); F(int,"BinkDoFrameAsync",(void*,unsigned,unsigned))(b,0,1);
 while(n<90&&now()-t<40){ if(F(int,"BinkWait",(void*))(b)){ usleep(1000); continue; } F(int,"BinkDoFrameAsyncWait",(void*,int))(b,-1); F(int,"BinkCopyToBuffer",(void*,void*,int,unsigned,unsigned,unsigned,unsigned))(b,p,b[0]*4,b[1],0,0,5); n++; if(n==60){ FILE*f=fopen("/tmp/vid.raw","wb"); fwrite(p,1,b[0]*b[1]*4,f); fclose(f); } F(void,"BinkNextFrame",(void*))(b); F(int,"BinkDoFrameAsync",(void*,unsigned,unsigned))(b,0,1); }
 printf("%d frames in %.1f s, frame number %u\n",n,now()-t,b[3]); F(void,"BinkClose",(void*))(b); puts("closed"); return 0; }
