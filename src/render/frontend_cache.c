#include "frontend_cache.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define LIMIT (16u*1024u*1024u)
#define KEY_LIMIT 128u
typedef struct {unsigned char *data;size_t size,capacity;} stream;
struct gp_frontend_cache {
    stream previous,current;unsigned char key[KEY_LIMIT];size_t key_size;
    gp_frontend_cache_clear clear;gp_frontend_cache_draw draw;void *context;
    int active,matching,disabled;
};
gp_frontend_cache *gp_frontend_cache_create(void){return calloc(1,sizeof(gp_frontend_cache));}
void gp_frontend_cache_destroy(gp_frontend_cache *c){if(c){free(c->previous.data);free(c->current.data);free(c);}}
static int replay(gp_frontend_cache *c){
    if(!c->clear(c->context))return 0;
    for(size_t at=0;at<c->current.size;){
        uint32_t n;memcpy(&n,c->current.data+at,4);at+=4;
        if(n>c->current.size-at||!c->draw(c->context,c->current.data+at,n))return 0;
        at+=n;
    }
    c->matching=0;return 1;
}
int gp_frontend_cache_begin(gp_frontend_cache *c,const void *key,size_t n,
    gp_frontend_cache_clear clear,gp_frontend_cache_draw draw,void *context){
    if(!c||c->active||!key||!n||n>KEY_LIMIT||!clear||!draw)return 0;
    c->clear=clear;c->draw=draw;c->context=context;c->current.size=0;c->disabled=0;
    c->matching=c->key_size==n&&!memcmp(c->key,key,n);
    memcpy(c->key,key,n);c->key_size=n;c->active=1;
    return c->matching||clear(context);
}
int gp_frontend_cache_submit(gp_frontend_cache *c,const void *command,size_t n){
    if(!c||!c->active||!command||!n||n>UINT32_MAX)return 0;
    if(c->disabled)return c->draw(c->context,command,n);
    if(n>LIMIT-4||c->current.size>LIMIT-n-4){
        if(!gp_frontend_cache_invalidate(c))return 0;
        return c->draw(c->context,command,n);
    }
    size_t old=c->current.size,needed=old+4+n;
    if(needed>c->current.capacity){
        size_t capacity=c->current.capacity?c->current.capacity:4096;
        while(capacity<needed)capacity=capacity>LIMIT/2?LIMIT:capacity*2;
        void *p=realloc(c->current.data,capacity);
        if(!p){if(!gp_frontend_cache_invalidate(c))return 0;return c->draw(c->context,command,n);}
        c->current.data=p;c->current.capacity=capacity;
    }
    uint32_t length=(uint32_t)n;memcpy(c->current.data+old,&length,4);
    memcpy(c->current.data+old+4,command,n);c->current.size=needed;
    if(c->matching){
        if(needed<=c->previous.size&&!memcmp(c->current.data+old,c->previous.data+old,n+4))return 1;
        return replay(c);
    }
    return c->draw(c->context,command,n);
}
int gp_frontend_cache_end(gp_frontend_cache *c,int *reused){
    if(!c||!c->active||!reused)return 0;
    *reused=0;
    if(c->matching){
        if(c->current.size==c->previous.size)*reused=1;
        else if(!replay(c))return 0;
    }
    if(c->disabled)c->key_size=0;
    else {stream swap=c->previous;c->previous=c->current;c->current=swap;}
    c->active=0;return 1;
}
int gp_frontend_cache_invalidate(gp_frontend_cache *c){
    if(!c)return 0;
    if(c->active&&c->matching&&!replay(c))return 0;
    c->disabled=1;c->key_size=0;return 1;
}
