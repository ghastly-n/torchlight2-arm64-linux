// Loads every model with its skeleton and materials, every picture, or every sound of the game through its own engine (KIND=model, picture, sound).
// The files have to be unpacked to /tmp/all, with the list of folders in /tmp/dirs.txt. CUR = where it is now, PROB = what went wrong, /tmp/skip = files to leave out.
#include <string>
#include <map>
#include <vector>
#include <exception>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <dlfcn.h>
typedef std::string S; struct Root{char b[4096];};
extern "C" int SDL_Init(unsigned);
static void*h; static void*f(const char*n,void*l=h){ void*p=dlsym(l,n); if(!p){ fprintf(stderr,"RES no symbol %s\n",n); exit(3);} return p; }
#define N1 "NSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEE"
static bool ends(const char*s,const char*e){ size_t a=strlen(s),b=strlen(e); return a>b&&!strcasecmp(s+a-b,e); }
int main(){ int from=atoi(getenv("FROM")),step=atoi(getenv("STEP")); S kind=getenv("KIND"); FILE*cur=fopen(getenv("CUR"),"w"),*prob=fopen(getenv("PROB"),"a"); setvbuf(cur,0,_IONBF,0); setvbuf(prob,0,_IONBF,0);
 std::vector<S> dirs; { FILE*d=fopen("/tmp/dirs.txt","r"); char l[1024]; while(fgets(l,1024,d)){ l[strcspn(l,"\n")]=0; dirs.push_back(l); } fclose(d); }
 int ok=0,bad=0,nd=0; auto mark=[&](int i,const char*n){ fseek(cur,0,0); fprintf(cur,"%d %s%-80s\n",i,n,""); fflush(cur); };
 if(kind=="sound"){ void*l=dlopen("libfmodex.dylib",2); void*s=0; ((int(*)(void**))f("FMOD_System_Create",l))(&s); fprintf(stderr,"RES init %d\n",((int(*)(void*,int,unsigned,void*))f("_ZN4FMOD6System4initEijPv",l))(s,64,0,0)); auto cs=(int(*)(void*,const char*,unsigned,void*,void**))f("_ZN4FMOD6System11createSoundEPKcjP22FMOD_CREATESOUNDEXINFOPPNS_5SoundE",l); auto rel=(int(*)(void*))f("_ZN4FMOD5Sound7releaseEv",l); auto play=(int(*)(void*,int,void*,bool,void**))f("_ZN4FMOD6System9playSoundE17FMOD_CHANNELINDEXPNS_5SoundEbPPNS_7ChannelE",l); auto up=(int(*)(void*))f("_ZN4FMOD6System6updateEv",l);
  for(size_t i=from;i<dirs.size();i+=step){ S p="/tmp/all/"+dirs[i]; DIR*d=opendir(p.c_str()); if(!d) continue; while(dirent*e=readdir(d)) if(ends(e->d_name,".wav")||ends(e->d_name,".ogg")){ S q=p+"/"+e->d_name; mark(i,e->d_name); void*x=0,*c=0; int r=cs(s,q.c_str(),ends(e->d_name,".ogg")?0x80:0x100,0,&x); if(r||!x){ bad++; fprintf(prob,"sound error %d %s\n",r,q.c_str()); fflush(prob); } else { ok++; play(s,-1,x,false,&c); up(s); rel(x); } } closedir(d); }
  fprintf(stderr,"RES finished ok %d bad %d\n",ok,bad); _Exit(0); }
 h=dlopen("libOgre.1.dylib",2); SDL_Init(0x20); Root*r=new Root; ((void(*)(void*,const S&,const S&,const S&))f("_ZN4Ogre4RootC1ERK" N1 "S9_S9_"))(r,S("Plugins_Opengl.cfg"),S("/tmp/o_"+kind+".cfg"),S("/tmp/o_"+kind+getenv("FROM")+".log"));
 void***v=((void***(*)(void*))f("_ZN4Ogre4Root21getAvailableRenderersEv"))(r); ((void(*)(void*,void*))f("_ZN4Ogre4Root15setRenderSystemEPNS_12RenderSystemE"))(r,v[0][0]); ((void*(*)(void*,bool,const S&,const S&))f("_ZN4Ogre4Root10initialiseEbRK" N1 "S9_"))(r,false,S("t"),S("")); std::map<S,S> m; m["title"]="t"; m["vsync"]="false"; m["FSAA"]="0";
 ((void*(*)(void*,const S&,unsigned,unsigned,bool,void*))f("_ZN4Ogre4Root18createRenderWindowERK" N1 "jjbPKNS1_3mapIS7_S7_NS1_4lessIS7_EENS_12STLAllocatorINS1_4pairIS8_S7_EENS_22CategorisedAllocPolicyILNS_14MemoryCategoryE8EEEEEEE"))(r,S("win"),64,64,false,&m);
 void*rg=((void*(*)())f("_ZN4Ogre20ResourceGroupManager12getSingletonEv"))(); auto add=(void(*)(void*,const S&,const S&,const S&,bool))f("_ZN4Ogre20ResourceGroupManager19addResourceLocationERK" N1 "S9_S9_b"); auto ini=(void(*)(void*,const S&))f("_ZN4Ogre20ResourceGroupManager23initialiseResourceGroupERK" N1); auto des=(void(*)(void*,const S&))f("_ZN4Ogre20ResourceGroupManager20destroyResourceGroupERK" N1);
 void*sm=((void*(*)(void*,const S&,const S&))f("_ZN4Ogre4Root18createSceneManagerERK" N1 "S9_"))(r,S("DefaultSceneManager"),S("sm")); auto ent=(void*(*)(void*,const S&,const S&,const S&))f("_ZN4Ogre12SceneManager12createEntityERK" N1 "S9_S9_"); auto clr=(void(*)(void*))f("_ZN4Ogre12SceneManager10clearSceneEv");
 auto ic=(void(*)(void*))f("_ZN4Ogre5ImageC1Ev"),id=(void(*)(void*))f("_ZN4Ogre5ImageD1Ev"); auto il=(void(*)(void*,const S&,const S&))f("_ZN4Ogre5Image4loadERK" N1 "S9_"); void*skm=((void*(*)())f("_ZN4Ogre15SkeletonManager12getSingletonEv"))(); struct SP{ void*vt,*rep,*use; int m; ~SP(){} SP(){} SP(const SP&){} }; auto skl=(SP(*)(void*,const S&,const S&,bool,void*,void*,bool))f("_ZN4Ogre15ResourceManager4loadERK" N1 "S9_bPNS_20ManualResourceLoaderEPKNS1_3mapIS7_S7_NS1_4lessIS7_EENS_12STLAllocatorINS1_4pairIS8_S7_EENS_22CategorisedAllocPolicyILNS_14MemoryCategoryE8EEEEEEEb");
 std::map<S,int> skip; if(FILE*k=fopen("/tmp/skip","r")){ char l[1024]; while(fgets(l,1024,k)){ l[strcspn(l,"\n")]=0; skip[l]=1; } fclose(k); }
 auto what=[&](const char*k,const S&g,const char*n){ bad++; try{ throw; }catch(const std::exception&e){ fprintf(prob,"%s %s/%s: %.200s\n",k,g.c_str(),n,e.what()); fflush(prob); }catch(...){ fprintf(prob,"%s %s/%s: unknown\n",k,g.c_str(),n); } };
 int un=0; for(size_t i=from;i<dirs.size();i+=step){ S g=dirs[i],p="/tmp/all/"+g; std::vector<S> fs; DIR*d=opendir(p.c_str()); if(!d) continue; while(dirent*e=readdir(d)) if(ends(e->d_name,".mesh")||ends(e->d_name,".skeleton")||ends(e->d_name,".dds")||ends(e->d_name,".png")||ends(e->d_name,".tga")||ends(e->d_name,".jpg")||ends(e->d_name,".material")) fs.push_back(e->d_name); closedir(d); if(fs.empty()) continue; nd++;
  mark(i,"(scripts)"); try{ add(rg,p+"/",S("FileSystem"),g,false); ini(rg,g); ok++; }catch(...){ what("scripts",g,""); }
  for(auto&n:fs){ if(skip.count(g+"/"+n)) continue; mark(i,n.c_str()); try{ if(kind=="picture"){ if(ends(n.c_str(),".mesh")||ends(n.c_str(),".skeleton")||ends(n.c_str(),".material")) continue; alignas(16) char im[1024]; memset(im,0,1024); ic(im); il(im,n,g); id(im); ok++; } else if(ends(n.c_str(),".mesh")){ char u[20]; snprintf(u,20,"e%d",un++); ent(sm,S(u),n,g); ok++; } else if(ends(n.c_str(),".skeleton")){ skl(skm,n,g,false,0,0,false); ok++; } }catch(...){ what(kind.c_str(),g,n.c_str()); } }
  mark(i,"(clean-up)"); try{ clr(sm); des(rg,g); }catch(...){ what("clean-up",g,""); } }
 fprintf(stderr,"RES finished folders %d ok %d bad %d\n",nd,ok,bad); _Exit(0); }
