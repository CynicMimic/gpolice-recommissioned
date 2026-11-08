#include "frontend_cache.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef struct {unsigned clear,draw;uint32_t pixels[8];size_t count;} target;
static int clear(void *p){target *t=p;t->clear++;t->count=0;memset(t->pixels,0,sizeof t->pixels);return 1;}
static int draw(void *p,const void *cmd,size_t bytes){target *t=p;assert(bytes==4&&t->count<8);memcpy(&t->pixels[t->count++],cmd,4);t->draw++;return 1;}
static void frame(gp_frontend_cache *c,target *t,uint32_t key,const uint32_t *cmd,size_t n,int expected){
    int reused=-1;assert(gp_frontend_cache_begin(c,&key,4,clear,draw,t));
    for(size_t i=0;i<n;i++)assert(gp_frontend_cache_submit(c,cmd+i,4));
    assert(gp_frontend_cache_end(c,&reused)&&reused==expected);
    assert(t->count==n&&!memcmp(t->pixels,cmd,n*4));
}
int main(void){
    gp_frontend_cache *c=gp_frontend_cache_create();assert(c);target t={0};
    uint32_t a[]={1,2,3},pulse[]={1,2,4},shorter[]={1,2},longer[]={1,2,5,6};
    frame(c,&t,7,a,3,0);assert(t.clear==1&&t.draw==3);
    frame(c,&t,7,a,3,1);assert(t.clear==1&&t.draw==3);
    frame(c,&t,7,pulse,3,0);assert(t.clear==2&&t.draw==6);
    frame(c,&t,7,shorter,2,0);assert(t.clear==3&&t.draw==8);
    frame(c,&t,7,longer,4,0);assert(t.clear==4&&t.draw==12);
    frame(c,&t,8,longer,4,0);assert(t.clear==5&&t.draw==16);
    assert(gp_frontend_cache_begin(c,&(uint32_t){8},4,clear,draw,&t));
    assert(gp_frontend_cache_submit(c,longer,4));assert(t.clear==5);
    assert(gp_frontend_cache_invalidate(c));assert(t.clear==6&&t.count==1);
    assert(gp_frontend_cache_submit(c,longer+1,4));int reused;
    assert(gp_frontend_cache_end(c,&reused)&&!reused);
    frame(c,&t,8,shorter,2,0);assert(t.clear==7);
    frame(c,&t,8,shorter,2,1);assert(t.clear==7);
    assert(gp_frontend_cache_invalidate(c));frame(c,&t,8,shorter,2,0);
    gp_frontend_cache_destroy(c);puts("PASS native frontend cache: exact match, pulse, length/order, resize key, texture mutation");
}
