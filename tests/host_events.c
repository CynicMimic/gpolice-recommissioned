#include "host.h"
#include "win32hle.h"
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <sched.h>
#include <stdio.h>

const recomp_dispatch_entry_t recomp_dispatch_table[] = {{0, NULL}};
const uint32_t recomp_dispatch_count = 0;
static atomic_uint consumed;
static uint32_t event(int manual) {
    uint32_t args[] = {0, (uint32_t)manual, 0, 0};
    return hle_call_guest(hle_resolve("CreateEventA"), 4, args);
}
static void *producer(void *ref) {
    for (unsigned i=0; i<2000; i++) {
        hle_event_signal(ref);
        while (atomic_load(&consumed) <= i) sched_yield();
    }
    hle_event_release(ref);
    return NULL;
}
int main(void) {
    recomp_host_init();
    uint32_t h=event(0); assert(h);
    void *ref=hle_event_retain(h); assert(ref);
    pthread_t thread; assert(!pthread_create(&thread, NULL, producer, ref));
    for (unsigned i=0; i<2000; i++) {
        assert(hle_wait(1, &h, 0, 1000)==0);
        assert(hle_wait(1, &h, 0, 0)==258);
        atomic_store(&consumed, i+1);
    }
    assert(!pthread_join(thread, NULL));
    ref=hle_event_retain(h); assert(ref);
    assert(hle_handle_close(h));
    uint32_t replacement=event(0); assert(replacement==h);
    /* An old callback keeps its event alive; it cannot signal a reused handle. */
    hle_event_signal(ref);
    assert(hle_wait(1, &replacement, 0, 0)==258);
    hle_event_release(ref);
    assert(hle_handle_close(replacement));
    h=event(1); ref=hle_event_retain(h); assert(ref);
    hle_event_signal(ref);
    assert(hle_wait(1, &h, 0, 0)==0 && hle_wait(1, &h, 0, 0)==0);
    uint32_t args[]={h};
    assert(hle_call_guest(hle_resolve("ResetEvent"), 1, args)==1);
    assert(hle_wait(1, &h, 0, 0)==258);
    hle_event_release(ref); assert(hle_handle_close(h));
    assert(hle_event_retain(h)==NULL && hle_event_retain(0)==NULL);
    puts("host events: 2000 threaded transitions, auto/manual reset, close and handle reuse pass");
    return 0;
}
