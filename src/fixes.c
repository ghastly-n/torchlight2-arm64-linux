/* Two crashes in the game itself, found by making every monster, item and skill once. TL2_NOFIXES=1 leaves both as they came. */
#include "macho.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define AT(p,o,t) (*(t*)((char*)(p)+(o)))
extern int tl_hook(void*,void*,void**);
/* ---- 1. a monster that a skill's layout made, deleted by the level ----
   Some skills (a boss's spore launcher) load a small layout with a monster in it. When the level is cleared it deletes that monster, but
   the skill's layout still lists it and deletes it again: a crash when leaving the area or closing. The game's own RemoveObjectInScene
   takes it off the list first, only when something other than the layout itself deletes the monster. */
static void (*unlist)(void*,void*); static void *(*o_mon)(void*),*(*o_clear)(void*); static __thread void *in_scene;
static int listed(uint8_t *sc,void *x){ unsigned left=AT(sc,0x140,uint32_t); void **n=left?AT(sc,0x130,void**):0; while(n&&left--){ if(n[5]==x) return 1; if(n[1]){ n=n[1]; while(n[0]) n=n[0]; } else { void **p=n[2]; while(p&&p[1]==(void*)n){ n=p; p=p[2]; } n=p; } } return 0; }
static void *h_mon(uint8_t *x){ uint8_t *sc=AT(x,0x58,uint8_t*); if(sc&&sc!=in_scene&&AT(x,0x38,void*)&&listed(sc,x)){ static int said; if(said++<20) fprintf(stderr,"fixes: monster taken off its skill's list before it is deleted\n"); unlist(sc,x); } return o_mon(x); }
static void *h_clear(void *sc){ void *was=in_scene; in_scene=sc; void *r=o_clear(sc); in_scene=was; return r; }
/* ---- 2. something to bump into without a collision shape ----
   The Shrine of Reflection (Act 1) names a shape file that does not exist, and a character touching it used the missing shape. Now there
   is nothing to bump into, as for the game's other objects without a shape. */
static int (*o_bump)(void*,void*,void*,float,void*,void*,void*,int);
static int h_bump(void *t,void *a,void *b,float r,void *c,void *d,void *e,int f){ uint8_t *m=((uint8_t*(*)(void*))(*(void***)t)[0x240/8])(t);
    if(m&&!AT(m,0x58,void*)){ static int said; if(said++<5) fprintf(stderr,"fixes: an object without a collision shape was left out\n"); return 0; } return o_bump(t,a,b,r,c,d,e,f); }
void fixes_hook(Image *im){ if(strcmp(im->name,"Torchlight2")||getenv("TL2_NOFIXES")) return; int n=0;
    void *a=macho_sym(im,"__ZN12CEditorScene25DeleteAllObjectsFromSceneEv"),*b=macho_sym(im,"__ZN8CMonsterD2Ev"),*c=macho_sym(im,"__ZN9CBaseUnit15sphereCollisionERKN4Ogre7Vector3ES3_fRS1_S4_S4_b"); unlist=macho_sym(im,"__ZN12CEditorScene19RemoveObjectInSceneEP17CEditorBaseObject");
    if(a&&b&&unlist&&tl_hook(a,h_clear,(void**)&o_clear)&&tl_hook(b,h_mon,(void**)&o_mon)) n++; if(c&&tl_hook(c,h_bump,(void**)&o_bump)) n++; fprintf(stderr,"fixes: %d of 2 in place\n",n); }
