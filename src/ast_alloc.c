#include "ast_alloc.h"

enum { ARENA_CHUNK_SIZE = 4096 };

void arena_init(Arena* arena) {
  arena->chunks = nullptr;
}

void arena_destroy(Arena* arena) {
  ArenaChunk* chunk = arena->chunks;
  while (chunk != nullptr) {
    ArenaChunk* next = chunk->next;
    free(chunk);
    chunk = next;
  }
  arena->chunks = nullptr;
}

static size_t align_up(size_t size) {
  size_t align = alignof(max_align_t);
  return (size + align - 1) & ~(align - 1);
}

static size_t chunk_data_padding(void) {
  size_t align = alignof(max_align_t);
  size_t offset = offsetof(ArenaChunk, data);
  return (align - (offset % align)) % align;
}

static ArenaChunk* new_chunk(size_t capacity) {
  ArenaChunk* chunk = malloc(sizeof(ArenaChunk) + capacity);
  if (chunk == nullptr) {
    fprintf(stderr, "clox: out of memory (AST)\n");
    exit(1);
  }
  chunk->next = nullptr;
  chunk->capacity = capacity;
  // data[] may start off a max_align_t boundary; skip that padding.
  chunk->used = chunk_data_padding();
  return chunk;
}

void* arena_alloc(Arena* arena, size_t size) {
  if (size == 0) {
    return nullptr;
  }

  size = align_up(size);
  ArenaChunk* chunk = arena->chunks;
  size_t padding = chunk_data_padding();
  if (chunk == nullptr || chunk->used + size > chunk->capacity) {
    size_t needed = size + padding;
    size_t capacity = needed > ARENA_CHUNK_SIZE ? needed : ARENA_CHUNK_SIZE;
    ArenaChunk* fresh = new_chunk(capacity);
    fresh->next = chunk;
    arena->chunks = fresh;
    chunk = fresh;
  }

  void* result = chunk->data + chunk->used;
  chunk->used += size;
  return result;
}

void* arena_grow_array(Arena* arena, void* pointer, size_t old_size,
                       size_t new_size) {
  void* result = arena_alloc(arena, new_size);
  if (result != nullptr && pointer != nullptr && old_size > 0) {
    size_t copy = old_size < new_size ? old_size : new_size;
    memcpy(result, pointer, copy);
  }
  return result;
}
