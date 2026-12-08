#ifndef CLOX_MEMORY_H
#define CLOX_MEMORY_H

#include "common.h"
#include "value.h"

typedef struct VM VM;

#define ALLOCATE(vm, type, count) \
  ((type*)reallocate((vm), nullptr, 0, sizeof(type) * (size_t)(count)))

#define FREE(vm, type, pointer) reallocate((vm), (pointer), sizeof(type), 0)

#define GROW_CAPACITY(capacity) ((capacity) < 8 ? 8 : (capacity) * 2)

#define GROW_ARRAY(vm, type, pointer, old_count, new_count) \
  ((type*)reallocate(                                       \
      (vm),                                                 \
      (pointer),                                            \
      sizeof(type) * (size_t)(old_count),                   \
      sizeof(type) * (size_t)(new_count)))

#define FREE_ARRAY(vm, type, pointer, old_count) \
  reallocate((vm), (pointer), sizeof(type) * (size_t)(old_count), 0)

void* reallocate(VM* vm, void* pointer, size_t old_size, size_t new_size);
void mark_object(VM* vm, Obj* object);
void mark_value(VM* vm, Value value);
void collect_garbage(VM* vm);
void free_objects(VM* vm);

#endif // CLOX_MEMORY_H
