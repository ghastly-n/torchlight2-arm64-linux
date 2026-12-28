#include <stdio.h>
#include <dlfcn.h>
#include <unistd.h>
int main(){ void*h=dlopen("libfmodex.dylib",2); void*s=0,*snd=0,*ch=0; 
#define F(n,a) ((int(*)a)dlsym(h,#n))
 printf("create %d\n",F(FMOD_System_Create,(void**))(&s)); int n=0,o=0; printf("drivers %d",F(_ZN4FMOD6System13getNumDriversEPi,(void*,int*))(s,&n)); printf(" n=%d\n",n); printf("init %d\n",F(_ZN4FMOD6System4initEijPv,(void*,int,unsigned,void*))(s,64,0,0));  printf("output type %d\n",o);
 printf("stream %d\n",F(_ZN4FMOD6System12createStreamEPKcjP22FMOD_CREATESOUNDEXINFOPPNS_5SoundE,(void*,const char*,unsigned,void*,void**))(s,"music/TL2Title.ogg",0x40,0,&snd)); printf("play %d\n",F(_ZN4FMOD6System9playSoundE17FMOD_CHANNELINDEXPNS_5SoundEbPPNS_7ChannelE,(void*,int,void*,int,void**))(s,-1,snd,0,&ch)); for(int i=0;i<30;i++){ F(_ZN4FMOD6System6updateEv,(void*))(s); usleep(100000);} unsigned p=0; ((int(*)(void*,unsigned*,unsigned))dlsym(h,"_ZN4FMOD7Channel11getPositionEPjj"))?0:0; return 0; }
