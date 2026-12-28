#include <string>
#include <sstream>
#include <fstream>
#include <iostream>
#include <thread>
#include <mutex>
#include <stdexcept>
#include <map>
#include <sys/stat.h>
#include <stdio.h>
#include <dirent.h>
#include <errno.h>
#include <string.h>
static std::mutex m; static thread_local int tl=5; int n;
int main(){ std::ostringstream o; o<<1.5<<' '<<-42<<' '<<std::to_string(123456789012ll)<<' '<<std::to_string(3.25f)<<' '<<std::hex<<255; printf("%s | %d %s %.3f %ls %lld\n",o.str().c_str(),7,"hi",2.5,L"wide",1ll<<40);
 try{ throw std::runtime_error("thrown"); }catch(std::exception&e){ printf("caught %s\n",e.what()); } try{ std::string("a").at(9);}catch(std::out_of_range&e){ puts("out_of_range"); } try{ std::map<int,int> q; q.at(3);}catch(...){ puts("map at"); }
 std::thread t[4]; for(auto&x:t) x=std::thread([]{ tl++; for(int i=0;i<20000;i++){ std::lock_guard<std::mutex> g(m); n++; } }); for(auto&x:t) x.join(); printf("threads %d tls %d\n",n,tl);
 { std::ofstream f("/tmp/x.t"); f<<"line one\n12 3.5\n"; } std::ifstream f("/tmp/X.T"); std::string s; std::getline(f,s); int a; double b; f>>a>>b; printf("%s %d %g\n",s.c_str(),a,b); struct stat st; printf("stat %d size %lld dir %d\n",stat("/tmp/x.t",&st),(long long)st.st_size,S_ISDIR(st.st_mode)); FILE*z=fopen("/nope/a","r"); printf("%p errno %d %s\n",(void*)z,errno,strerror(errno)); int p,q; char w[9]; sscanf("10-20 abc","%d-%d %8s",&p,&q,w); printf("%d %d %s\n",p,q,w); std::wstring ws=std::to_wstring(-77); printf("%ls %d\n",ws.c_str(),(int)isalpha('x')); FILE*r=fopen("/tmp/x.t","r"); int c=getc(r); printf("getc %c%c\n",c,getc(r)); return 0; }
