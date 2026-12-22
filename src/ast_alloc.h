#ifndef CLOX_AST_ALLOC_H
#define CLOX_AST_ALLOC_H

#include "common.h"

// Compile-lifetime bump allocator for the AST. Not GC / not VM.
// See docs/FAQ.md.

typedef struct ArenaChunk {
  struct ArenaChunk* next;
  size_t capacity;
  size_t used;
  unsigned char data[];
} ArenaChunk;

typedef struct {
  ArenaChunk* chunks;
} Arena;

void arena_init(Arena* arena);
void arena_destroy(Arena* arena);
void* arena_alloc(Arena* arena, size_t size);

#define AST_ALLOCATE(arena, type, count) \
  ((type*)arena_alloc((arena), sizeof(type) * (size_t)(count)))

// Grow by allocating a new block and copying. The old block stays until
// arena_destroy.
#define AST_GROW_ARRAY(arena, type, pointer, old_count, new_count) \
  ((type*)arena_grow_array((arena), (pointer),                     \
                           sizeof(type) * (size_t)(old_count),     \
                           sizeof(type) * (size_t)(new_count)))

void* arena_grow_array(Arena* arena, void* pointer, size_t old_size,
                       size_t new_size);

#endif // CLOX_AST_ALLOC_H
