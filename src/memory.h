#ifndef CLOX_MEMORY_H
#define CLOX_MEMORY_H

#include "common.h"
#include "heap.h"
#include "value.h"

#define ALLOCATE(heap, type, count) \
    ((type*)reallocate((heap), nullptr, 0, sizeof(type) * (size_t)(count)))

#define FREE(heap, type, pointer) reallocate((heap), (pointer), sizeof(type), 0)

#define GROW_CAPACITY(capacity) ((capacity) < 8 ? 8 : (capacity) * 2)

#define GROW_ARRAY(heap, type, pointer, old_count, new_count) \
  ((type*)reallocate(                                         \
      (heap),                                                 \
      (pointer),                                              \
      sizeof(type) * (size_t)(old_count),                     \
      sizeof(type) * (size_t)(new_count)))

#define FREE_ARRAY(heap, type, pointer, old_count) \
  reallocate((heap), (pointer), sizeof(type) * (size_t)(old_count), 0)

void* reallocate(Heap* heap, void* pointer, size_t old_size, size_t new_size);
void mark_object(Heap* heap, Obj* object);
void mark_value(Heap* heap, Value value);
void collect_garbage(Heap* heap);
void free_objects(Heap* heap);

#endif // CLOX_MEMORY_H
