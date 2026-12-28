// Draws a red square in green mist at several distances: without a shader, and with each of the game's own shaders for things that move. Both must look the same.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <dlfcn.h>
#define F(n,a) ((void(*)a)dlsym((void*)-2,#n))
#define I(n,a) ((int(*)a)dlsym((void*)-2,#n))
#define P(n,a) ((void*(*)a)dlsym((void*)-2,#n))
static void persp(float*m,float z,bool withz){ memset(m,0,64); m[0]=m[5]=1; m[10]=-1.001f; m[11]=-1; m[14]=-1; if(withz){ m[14]=-1.001f*-z-1; m[15]=z; } }
int main(int,char**){ setvbuf(stdout,0,_IONBF,0); I(SDL_Init,(unsigned))(0x20); void*w=P(SDL_CreateWindow,(const char*,int,int,int,int,unsigned))("t",0,0,200,200,2); void*c=P(SDL_GL_CreateContext,(void*))(w); if(!c){ printf("%p %s\n",w,((const char*(*)())dlsym((void*)-2,"SDL_GetError"))()); puts("no context"); return 1; }
 F(glEnable,(int))(0xB60); F(glFogi,(int,int))(0xB65,0x2601); F(glFogf,(int,float))(0xB63,20); F(glFogf,(int,float))(0xB64,100); float g[4]={0,1,0,1}; F(glFogfv,(int,float*))(0xB66,g); int bad=0;
 const char*names[]={"","hardwareSkinning_vp","hardwareSkinningOne_vp","hardwareSkinningTwo_vp","hardwareSkinningThree_vp","hardwareSkinningEnviro_vp","hardwareSkinningEnviroOne_vp","hardwareSkinningSecondary_vp","hardwareSkinningEnviroOneSecondary_vp","hardwareSkinningOneSecondary_vp"}; unsigned char ref[3][4];
 for(int n=0;n<10;n++){ unsigned pr=0; if(n){ std::string f=std::string("programs/glsl/")+names[n]+".glsl"; FILE*h=fopen(f.c_str(),"rb"); if(!h){ printf("no %s\n",f.c_str()); bad++; continue; } static char b[65536]; b[fread(b,1,65535,h)]=0; const char*q=b; unsigned s=I(glCreateShader,(int))(0x8B31); F(glShaderSource,(unsigned,int,const char**,int*))(s,1,&q,0); F(glCompileShader,(unsigned))(s); int ok; F(glGetShaderiv,(unsigned,int,int*))(s,0x8B81,&ok); pr=I(glCreateProgram,())(); F(glAttachShader,(unsigned,unsigned))(pr,s);
   const char*at[]={"vertex","blendIndices","blendWeights","normal"}; int ix[]={0,7,1,2}; for(int i=0;i<4;i++) F(glBindAttribLocation,(unsigned,int,const char*))(pr,ix[i],at[i]); F(glLinkProgram,(unsigned))(pr); int lk; F(glGetProgramiv,(unsigned,int,int*))(pr,0x8B82,&lk); if(!ok||!lk){ printf("%s does not compile\n",names[n]); bad++; continue; } F(glUseProgram,(unsigned))(pr); }
  for(int k=0;k<3;k++){ float z=k==0?30:k==1?60:90,m[16]; F(glClear,(int))(0x4000); 
   if(!n){ persp(m,z,false); F(glMatrixMode,(int))(0x1701); F(glLoadMatrixf,(float*))(m); F(glMatrixMode,(int))(0x1700); F(glLoadIdentity,())(); F(glTranslatef,(float,float,float))(0,0,-z); F(glColor3f,(float,float,float))(1,0,0); F(glBegin,(int))(7); for(int i=0;i<4;i++) F(glVertex3f,(float,float,float))((i==1||i==2)?200:-200,i>1?200:-200,0); F(glEnd,())(); }
   else { auto L=[&](const char*u){ return I(glGetUniformLocation,(unsigned,const char*))(pr,u); }; persp(m,z,true); F(glUniformMatrix4fv,(int,int,int,float*))(L("viewProjectionMatrix"),1,0,m); float v[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,-z,1}; if(!strstr(names[n],"Enviro")) F(glUniformMatrix4fv,(int,int,int,float*))(L("viewMatrix"),1,0,v); /* the game never sets it for these */ float id[12]={1,0,0,0,1,0,0,0,1,0,0,0}; F(glUniformMatrix4x3fv,(int,int,int,float*))(L("worldMatrix3x4Array"),1,0,id); float red[4]={1,0,0,1}; F(glUniform4fv,(int,int,float*))(L("emissive"),1,red);
    F(glVertexAttrib4f,(int,float,float,float,float))(7,0,0,0,0); F(glVertexAttrib4f,(int,float,float,float,float))(1,1,0,0,0); F(glVertexAttrib3f,(int,float,float,float))(2,0,0,1); float q[16]={-200,-200,0,1,200,-200,0,1,200,200,0,1,-200,200,0,1}; F(glEnableVertexAttribArray,(int))(0); F(glVertexAttribPointer,(int,int,int,int,int,void*))(0,4,0x1406,0,0,q); F(glDrawArrays,(int,int,int))(7,0,4); F(glDisableVertexAttribArray,(int))(0); }
   unsigned char p[4]; F(glReadPixels,(int,int,int,int,int,int,void*))(32,32,1,1,0x1908,0x1401,p); if(!n) memcpy(ref[k],p,4); int d=abs(p[0]-ref[k][0])+abs(p[1]-ref[k][1]); if(d>6) bad++; printf("%-30s distance %2.0f: red %3d mist %3d  %s\n",n?names[n]:"no shader",z,p[0],p[1],d>6?"DIFFERENT":"ok"); }
  if(n) F(glUseProgram,(unsigned))(0); }
 printf(bad?"FAIL %d\n":"all the same, ok\n",bad); return bad; }
