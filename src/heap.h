#ifndef CLOX_HEAP_H
#define CLOX_HEAP_H

#include "common.h"
#include "table.h"
#include "value.h"

typedef struct Obj Obj;
typedef struct Heap Heap;

// Mark execution / client roots. Called from collect_garbage().
typedef void (*HeapMarkRootsFn)(Heap* heap, void* ctx);

struct Heap {
  Obj* objects;
  Table strings;
  size_t bytes_allocated;
  size_t next_gc;
  Obj** gray_stack;
  int gray_count;
  int gray_capacity;

  // Compile-time temporary roots (constants, in-flight interned strings).
  Value* temp_roots;
  int temp_root_count;
  int temp_root_capacity;

  // EmitFun* head while compile() runs; nullptr otherwise.
  void* compiler_roots;

  HeapMarkRootsFn mark_roots;
  void* roots_ctx;
};

void init_heap(Heap* heap);
void free_heap(Heap* heap);
void heap_set_root_marker(Heap* heap, HeapMarkRootsFn mark_roots, void* ctx);
void heap_push_temp(Heap* heap, Value value);
void heap_pop_temp(Heap* heap);

#endif // CLOX_HEAP_H
