#include "win32hle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
int main(void){
#ifdef HLE_FLAT
 char out[32];assert(hle_vm_read(0,NULL,0));assert(!hle_vm_read(0,out,1));assert(!hle_vm_read(UINT32_MAX,out,2));
 assert(!hle_heap_alloc(UINT32_MAX,0));
 uint32_t vm=hle_vm_reserve(0,65536);assert(vm);memset(hle_ptr(vm),37,65536);
 assert(hle_vm_read(vm+65504,out,32)&&out[0]==37);assert(!hle_vm_read(vm+65505,out,32));
 hle_vm_release(vm,65536);assert(!hle_vm_read(vm,out,1));
 void *blocks[1024];
 for(int i=0;i<1024;i++){blocks[i]=hle_heap_alloc(32,1);assert(blocks[i]);memset(blocks[i],i%127,32);}
 for(int i=1023;i>=0;i--){assert(hle_vm_read(hle_va(blocks[i]),out,32)&&out[0]==i%127);}
 for(int i=0;i<1024;i++){
  void *next=hle_heap_realloc(blocks[i],100,1);assert(next);blocks[i]=next;
  assert(hle_vm_read(hle_va(next)+32,out,32)&&out[0]==0);
  assert(!hle_vm_read(hle_va(next)+99,out,2));
  assert(!hle_heap_realloc(next,UINT32_MAX,0));assert(hle_vm_read(hle_va(next),out,32));
 }
 for(int i=0;i<1024;i++){uint32_t va=hle_va(blocks[i]);hle_heap_free(blocks[i]);assert(!hle_vm_read(va,out,1));}
 puts("32-bit owned VM/heap bounds, 1024 allocations, resizing, overflow and stale reads passed");
#else
 puts("flat-memory checks require a 32-bit build");
#endif
}
