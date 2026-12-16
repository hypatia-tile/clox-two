#include "chunk.h"

#include "heap.h"

#include "memory.h"

void init_chunk(Chunk* chunk) {
  chunk->count = 0;
  chunk->capacity = 0;
  chunk->code = nullptr;
  chunk->lines = nullptr;
  init_value_array(&chunk->constants);
}

void free_chunk(Heap* heap, Chunk* chunk) {
  FREE_ARRAY(heap, uint8_t, chunk->code, chunk->capacity);
  FREE_ARRAY(heap, int, chunk->lines, chunk->capacity);
  free_value_array(heap, &chunk->constants);
  init_chunk(chunk);
}

void write_chunk(Heap* heap, Chunk* chunk, uint8_t byte, int line) {
  if (chunk->capacity < chunk->count + 1) {
    int old_capacity = chunk->capacity;
    chunk->capacity = GROW_CAPACITY(old_capacity);
    chunk->code =
        GROW_ARRAY(heap, uint8_t, chunk->code, old_capacity, chunk->capacity);
    chunk->lines =
        GROW_ARRAY(heap, int, chunk->lines, old_capacity, chunk->capacity);
  }

  chunk->code[chunk->count] = byte;
  chunk->lines[chunk->count] = line;
  chunk->count++;
}

int add_constant(Heap* heap, Chunk* chunk, Value value) {
  heap_push_temp(heap, value);
  write_value_array(heap, &chunk->constants, value);
  heap_pop_temp(heap);
  return chunk->constants.count - 1;
}
