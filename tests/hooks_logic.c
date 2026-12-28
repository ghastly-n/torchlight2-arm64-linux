/* Linux program: the logic of src/hooks.c against a stand-in for the game's memory. gcc -O1 -w tests/hooks_logic.c && ./a.out */
#include <sys/mman.h>
#define mprotect(a,n,p) mprotect(a,n,(p)|PROT_EXEC)   /* here the changed code shares a page with the code changing it */
#include "../src/hooks.c"
#include <unistd.h>
double tl_sound_delay(void){ return 0; } int i_snprintf(char*b,size_t n,const char*f,void*a){ return 0; } Image *g_img[64]; int g_nimg; void tl_pool_stats(char*b,size_t n){} void *macho_sym(Image*i,const char*n){ return 0; }
#define T(n,c) printf("%-34s %s\n",n,(c)?"ok":"FAIL")
static int W=3072,HH=1782,built,bw,wards,en_calls,uw,helm; static uint8_t *g,*ch,*inv;
static int fw(void*v){ return W; } static int fh(void*v){ return HH; }
__attribute__((noinline,patchable_function_entry(4))) static void game_scale(void *x){ volatile int a[8]; a[1]=1; uint8_t*G_=x; int w=fw(0),h=fh(0); if(w!=AT(G_,0x474,int)||h!=AT(G_,0x478,int)){ built++; bw=w; AT(G_,0x474,int)=w; AT(G_,0x478,int)=h; } usleep(0); }
__attribute__((noinline,patchable_function_entry(4))) static void game_ward(void*w,void*i,int f){ volatile int a[8]; a[2]=f; wards++; usleep(0); }
__attribute__((noinline,patchable_function_entry(4))) static void game_uw(uint8_t*c,int f){ volatile int a[8]; a[2]=f; uw++; ((void(*volatile)(void*,void*,int))game_ward)(AT(c,0x7e8,void*),AT(c,0x768,void*),f); usleep(0); }
__attribute__((noinline,patchable_function_entry(4))) static void game_inv(void*a,int e,void*o){ volatile int b[8]; b[2]=e; ((void(*volatile)(uint8_t*,int))game_uw)(ch,1); usleep(0); }
static void *one(void){ return g; } static int flag(void*c,int f){ return helm; } static int geti(void*s,unsigned k){ return 1; }
int main(){ setvbuf(stdout,0,_IONBF,0); G=calloc(1,0x7b00000); g=calloc(1,4096); ch=calloc(1,4096); inv=calloc(1,4096); vp_w=fw; vp_h=fh; g_client=one; g_settings=one; g_flag=flag; g_int=geti; AT(g,0x80,void*)=g; AT(g,0x46a,uint8_t)=1; AT(g,0x474,int)=W; AT(g,0x478,int)=HH;
    T("hook 1",tl_hook(game_scale,h_scale,(void**)&o_scale)); T("hook 2",tl_hook(game_ward,h_ward,(void**)&o_ward)); T("hook 3",tl_hook(game_uw,h_uw,(void**)&o_uw)); T("hook 4",tl_hook(game_inv,h_inv,(void**)&o_inv)); void (*volatile sc)(void*)=(void*)game_scale; void (*volatile iv)(void*,int,void*)=(void*)game_inv; void (*volatile up)(uint8_t*,int)=(void*)game_uw;
    sc(g); T("still: nothing rebuilt",built==0); for(int i=0;i<12;i++){ W-=80; sc(g); usleep(16000); } T("sliding: nothing rebuilt",built==0); for(int i=0;i<8;i++){ sc(g); usleep(16000); } T("stopped: rebuilt once, right size",built==1&&bw==W); built=0; double t=now(); while(now()-t<1.6){ W-=1; sc(g); usleep(16000); } T("never stops: rebuilt now and then",built>=1&&built<=3); AT(g,0x46a,uint8_t)=0; W+=500; built=0; sc(g); T("switched off: untouched",built==1);
    uint8_t *slots[3],*eq[3]; for(int i=0;i<3;i++){ slots[i]=calloc(1,256); eq[i]=malloc(16); AT(slots[i],0x68,void*)=eq[i]; } AT(inv,0x40,uint8_t**)=slots; AT(inv,0x48,int)=3; AT(inv,0x4c,uint32_t)=3; AT(ch,0x7e8,void*)=ch+8; AT(ch,0x768,void*)=inv;
    iv(0,0,0); T("first opening: built",wards==1); iv(0,0,0); iv(0,0,0); T("opened again: kept",wards==1); helm=1; iv(0,0,0); T("helmet switched: built",wards==2); AT(slots[2],0x68,void*)=eq[0]; iv(0,0,0); T("other gear: built",wards==3); up(ch,1); T("asked by the game itself: built",wards==4); iv(0,0,0); T("then kept",wards==4); up(ch,0); iv(0,0,0); T("after an unforced one: built",wards==6); return 0; }
