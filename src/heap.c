#include "heap.h"

#include "memory.h"

void init_heap(Heap* heap) {
  heap->objects = nullptr;
  init_table(&heap->strings);
  heap->bytes_allocated = 0;
  heap->next_gc = 1024 * 1024;
  heap->gray_stack = nullptr;
  heap->gray_count = 0;
  heap->gray_capacity = 0;
  heap->temp_roots = nullptr;
  heap->temp_root_count = 0;
  heap->temp_root_capacity = 0;
  heap->compiler_roots = nullptr;
  heap->mark_roots = nullptr;
  heap->roots_ctx = nullptr;
}

void free_heap(Heap* heap) {
  free_table(heap, &heap->strings);
  free_objects(heap);
  free(heap->temp_roots);
  heap->temp_roots = nullptr;
  heap->temp_root_count = 0;
  heap->temp_root_capacity = 0;
}

void heap_set_root_marker(Heap* heap, HeapMarkRootsFn mark_roots, void* ctx) {
  heap->mark_roots = mark_roots;
  heap->roots_ctx = ctx;
}

void heap_push_temp(Heap* heap, Value value) {
  if (heap->temp_root_capacity < heap->temp_root_count + 1) {
    int old_capacity = heap->temp_root_capacity;
    heap->temp_root_capacity = GROW_CAPACITY(old_capacity);
    heap->temp_roots =
        (Value*)realloc(heap->temp_roots,
                        sizeof(Value) * (size_t)heap->temp_root_capacity);
    if (heap->temp_roots == nullptr) {
      fprintf(stderr, "clox: out of memory\n");
      exit(1);
    }
  }
  heap->temp_roots[heap->temp_root_count++] = value;
}

void heap_pop_temp(Heap* heap) {
  heap->temp_root_count--;
}
