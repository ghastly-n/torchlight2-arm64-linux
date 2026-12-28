// The way the game asks a web server something: through curl's "multi" calls, then curl_easy_getinfo for the answer code. URL = address; prints code, size and result.
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <dlfcn.h>
#include <unistd.h>
#define D(n) dlsym((void*)-2,#n)
static size_t got(char*p,size_t a,size_t b,void*u){ ((std::string*)u)->append(p,a*b); return a*b; }
struct M{ int msg; void*e; union{ void*p; int r; }; };
int main(){ setvbuf(stdout,0,_IONBF,0); ((int(*)(long))D(curl_global_init))(3); void*e=((void*(*)())D(curl_easy_init))(),*m=((void*(*)())D(curl_multi_init))(); auto so=(int(*)(void*,int,...))D(curl_easy_setopt),gi=(int(*)(void*,int,...))D(curl_easy_getinfo); std::string s;
 so(e,10002,getenv("URL")); so(e,64,1L); so(e,81,2L); so(e,78,5L); so(e,13,10L); so(e,99,1L); so(e,20011,got); so(e,10001,&s); if(getenv("POST")){ so(e,47,1L); so(e,60,(long)5); so(e,10015,"a=b&c"); }
 ((int(*)(void*,void*))D(curl_multi_add_handle))(m,e); for(int i=0;i<1500;i++){ int n; ((int(*)(void*,int*))D(curl_multi_perform))(m,&n); int left; while(M*x=((M*(*)(void*,int*))D(curl_multi_info_read))(m,&left)) if(x->msg==1){ long code=-1; int r=gi(x->e,0x200002,&code); printf("RESULT transfer %d, asked %d, code %ld, %zu bytes\n",x->r,r,code,s.size()); return 0; } usleep(10000); } puts("RESULT timeout"); return 1; }
