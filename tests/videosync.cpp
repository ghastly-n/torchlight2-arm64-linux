// Plays the sound of a story video through the game's own sound code, and writes down the video clock. Compare with videosync.py
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <unistd.h>
#include <time.h>
static double now(){ timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }
#define F(h,r,n,a) ((r(*)a)dlsym(h,n))
int main(){ setvbuf(stdout,0,_IONBF,0); void*g=dlopen("Torchlight2",2),*f=dlopen("libfmodex.dylib",2),*b=dlopen("libBink.dylib",2); void*s=0; printf("fmod %d\n",F(f,int,"FMOD_System_Create",(void**))(&s)); printf("init %d\n",F(f,int,"_ZN4FMOD6System4initEijPv",(void*,int,unsigned,void*))(s,64,0,0));
 F(g,void,"_Z18Bink_InitFMODAudioPN4FMOD6SystemE",(void*))(s); int track=atoi(getenv("TRACK")?getenv("TRACK"):"0"); F(b,void,"BinkSetSoundTrack",(unsigned,int*))(1,&track); char*v=F(b,char*,"BinkOpen",(const char*,unsigned))(getenv("VID"),0x4000); if(!v){ puts("no video"); return 1; }
 F(b,void,"BinkSetVolume",(void*,int,int))(v,track,32768); F(b,void,"BinkGoto",(void*,unsigned,int))(v,2,0); F(b,int,"BinkDoFrameAsync",(void*,unsigned,unsigned))(v,0,1);
 double t0=now(); int k=0,fr=0; while(now()-t0<atof(getenv("SECS"))){ int w=F(b,int,"BinkWait",(void*))(v); if(!w&&fr==0){ fr=1; F(b,int,"BinkDoFrameAsyncWait",(void*,int))(v,-1); } F(f,int,"_ZN4FMOD6System6updateEv",(void*))(s); if(k++%50==0) printf("CLOCK %.4f %.4f %d\n",now(),*(double*)(v+0x1b18)+now()-*(double*)(v+0x1b10),w); usleep(10000); } return 0; }
