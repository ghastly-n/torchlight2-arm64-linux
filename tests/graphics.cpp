#include <string>
#include <map>
#include <stdio.h>
#include <dlfcn.h>
typedef std::string S; struct Root{char b[4096];};
extern "C" int SDL_Init(unsigned);
int main(){ void*h=dlopen("libOgre.1.dylib",2); printf("ogre %d\n",h!=0); SDL_Init(0x20);
 static const char *ctor="_ZN4Ogre4RootC1ERKNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEES9_S9_",*ini="_ZN4Ogre4Root10initialiseEbRKNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEES9_",*srs="_ZN4Ogre4Root15setRenderSystemEPNS_12RenderSystemE",*crw="_ZN4Ogre4Root18createRenderWindowERKNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEEjjbPKNS1_3mapIS7_S7_NS1_4lessIS7_EENS_12STLAllocatorINS1_4pairIS8_S7_EENS_22CategorisedAllocPolicyILNS_14MemoryCategoryE8EEEEEEE",*gar="_ZN4Ogre4Root21getAvailableRenderersEv",*rof="_ZN4Ogre4Root14renderOneFrameEv";
 Root*r=new Root; ((void(*)(void*,const S&,const S&,const S&))dlsym(h,ctor))(r,S("Plugins_Opengl.cfg"),S("/tmp/ogre.cfg"),S("/tmp/ogretest.log"));
 void***v=((void***(*)(void*))dlsym(h,gar))(r); printf("renderers %p\n",v[0][0]); ((void(*)(void*,void*))dlsym(h,srs))(r,v[0][0]);
 ((void*(*)(void*,bool,const S&,const S&))dlsym(h,ini))(r,false,S("t"),S("")); std::map<S,S> m; m["title"]="t"; m["vsync"]="true"; m["FSAA"]="0";
 void*w=((void*(*)(void*,const S&,unsigned,unsigned,bool,void*))dlsym(h,crw))(r,S("win"),800,600,false,&m); printf("window %p\n",w); fflush(stdout);
 for(int i=0;i<8000;i++) { if(i%3000==2999) for(volatile long q=0;q<60000000;q++); printf("frame %d\n",((int(*)(void*))dlsym(h,rof))(r)); } fflush(stdout); return 0; }
