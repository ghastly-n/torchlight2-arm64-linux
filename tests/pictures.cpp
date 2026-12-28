// Pictures from the store must equal freshly decoded ones, and changing one must not change the next.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <time.h>
#include <string>
static double now(){ timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec*1e3+t.tv_nsec/1e6; }
// goes through Ogre, which is where the store sits
int main(){ void*h=dlopen("libOgre.1.dylib",2),*f=dlopen("libFreeImage.dylib",2);
#define F(r,n,a) ((r(*)a)dlsym(f,"FreeImage_" #n))
 F(void,Initialise,(int))(0); void*d=F(void*,AllocateT,(int,int,int,int,unsigned,unsigned,unsigned))(1,1024,1024,32,0xff0000,0xff00,0xff); unsigned char*p=F(unsigned char*,GetBits,(void*))(d); for(int i=0;i<1024*1024*4;i++) p[i]=(i>>7)^(i*7>>11); void*m=F(void*,OpenMemory,(void*,unsigned))(0,0); F(int,SaveToMemory,(int,void*,void*,int))(13,d,m,0); unsigned char*q; unsigned n; F(int,AcquireMemory,(void*,unsigned char**,unsigned*))(m,&q,&n); printf("png %u bytes\n",n);
 // Ogre's own reference to the function
 void*(*load)(int,void*,int)=(void*(*)(int,void*,int))dlsym(RTLD_DEFAULT,"tl2_test_load"); if(!load) load=F(void*,LoadFromMemory,(int,void*,int)); int bad=0; double t0=0,t1=0; for(int k=0;k<12;k++){ void*mm=F(void*,OpenMemory,(void*,unsigned))(q,n); double a=now(); void*x=load(13,mm,0); a=now()-a; if(k) t1+=a/11; else t0=a; unsigned char*z=F(unsigned char*,GetBits,(void*))(x); if(memcmp(z,p,1024*1024*4)) bad++; memset(z,k,5000); F(void,Unload,(void*))(x); F(void,CloseMemory,(void*))(mm); } printf("%-30s %s\n","12 loads identical",bad?"FAIL":"ok"); printf("first %.1f ms, later %.1f ms\n",t0,t1); return 0; }
