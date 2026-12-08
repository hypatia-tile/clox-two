#ifndef CLOX_MEMORY_H
#define CLOX_MEMORY_H

#include "common.h"
#include "value.h"

#define ALLOCATE(type, count) \
  ((type*)reallocate(nullptr, 0, sizeof(type) * (size_t)(count)))

#define FREE(type, pointer) reallocate(pointer, sizeof(type), 0)

#define GROW_CAPACITY(capacity) ((capacity) < 8 ? 8 : (capacity) * 2)

#define GROW_ARRAY(type, pointer, old_count, new_count) \
  ((type*)reallocate(                                   \
      (pointer),                                        \
      sizeof(type) * (size_t)(old_count),               \
      sizeof(type) * (size_t)(new_count)))

#define FREE_ARRAY(type, pointer, old_count) \
  reallocate((pointer), sizeof(type) * (size_t)(old_count), 0)

void* reallocate(void* pointer, size_t old_size, size_t new_size);
void mark_object(Obj* object);
void mark_value(Value value);
void collect_garbage(void);
void free_objects(void);

#endif // CLOX_MEMORY_H
