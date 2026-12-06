#include "crash_context.h"
#include <stdatomic.h>
#include <time.h>
#include <stdio.h>
_Static_assert(ATOMIC_INT_LOCK_FREE==2,"Crash context requires lock-free integers");
enum { WIDTH=1024, EVENTS=8 };
typedef struct { atomic_uint version,length,bytes[WIDTH]; } record;
static record state,failure,graphics,events[EVENTS];
static atomic_uint event_count;
/* Single normal-thread writer. A signal or worker never waits for a writer. */
static void publish(record *r,const char *text){
    atomic_fetch_add_explicit(&r->version,1,memory_order_seq_cst);
    unsigned n=0;
    while(text&&text[n]&&n<WIDTH-1){atomic_store_explicit(&r->bytes[n],(unsigned char)text[n],memory_order_seq_cst);n++;}
    atomic_store_explicit(&r->length,n,memory_order_seq_cst);
    atomic_fetch_add_explicit(&r->version,1,memory_order_seq_cst);
}
void gp_crash_context_graphics(const char *text){publish(&graphics,text);}
void gp_crash_context_state(const char *text){
    char line[WIDTH];struct timespec now={0};clock_gettime(CLOCK_MONOTONIC,&now);
    snprintf(line,sizeof line,"monotonic=%lld.%03ld %s",(long long)now.tv_sec,now.tv_nsec/1000000,text?text:"");
    publish(&state,line);
}
void gp_crash_context_failure(const char *text){publish(&failure,text);}
void gp_crash_context_event(const char *text){
    char line[WIDTH];struct timespec now={0};clock_gettime(CLOCK_MONOTONIC,&now);
    snprintf(line,sizeof line,"monotonic=%lld.%03ld %s",(long long)now.tv_sec,now.tv_nsec/1000000,text?text:"");
    unsigned n=atomic_load_explicit(&event_count,memory_order_seq_cst);
    publish(&events[n%EVENTS],line);atomic_store_explicit(&event_count,n+1,memory_order_seq_cst);
}
static size_t append(char *out,size_t cap,size_t n,const char *s){while(*s&&n<cap)out[n++]=*s++;return n;}
static size_t copy_record(char *out,size_t cap,size_t n,record *r){
    unsigned version=atomic_load_explicit(&r->version,memory_order_seq_cst);
    if(!version)return n;
    if(version&1)return append(out,cap,n,"[context update interrupted]\n");
    size_t start=n;unsigned length=atomic_load_explicit(&r->length,memory_order_seq_cst);
    if(length>=WIDTH)length=WIDTH-1;
    for(unsigned i=0;i<length&&n<cap;i++)out[n++]=(char)atomic_load_explicit(&r->bytes[i],memory_order_seq_cst);
    if(version!=atomic_load_explicit(&r->version,memory_order_seq_cst))return append(out,cap,start,"[context changed during crash]\n");
    return append(out,cap,n,"\n");
}
size_t gp_crash_context_copy(char *out,size_t cap){
    size_t n=append(out,cap,0,"graphics_context (published before signal):\n");
    n=copy_record(out,cap,n,&graphics);
    n=append(out,cap,n,"last_engine_state (published before signal):\n");
    n=copy_record(out,cap,n,&state);n=copy_record(out,cap,n,&failure);
    n=append(out,cap,n,"recent_engine_events_oldest_first:\n");
    unsigned end=atomic_load_explicit(&event_count,memory_order_seq_cst),count=end<EVENTS?end:EVENTS;
    for(unsigned i=end-count;i!=end;i++)n=copy_record(out,cap,n,&events[i%EVENTS]);
    return n;
}
