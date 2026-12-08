#include "chunk.h"

#include "memory.h"
#include "vm.h"

void init_chunk(Chunk* chunk) {
  chunk->count = 0;
  chunk->capacity = 0;
  chunk->code = nullptr;
  chunk->lines = nullptr;
  init_value_array(&chunk->constants);
}

void free_chunk(VM* vm, Chunk* chunk) {
  FREE_ARRAY(vm, uint8_t, chunk->code, chunk->capacity);
  FREE_ARRAY(vm, int, chunk->lines, chunk->capacity);
  free_value_array(vm, &chunk->constants);
  init_chunk(chunk);
}

void write_chunk(VM* vm, Chunk* chunk, uint8_t byte, int line) {
  if (chunk->capacity < chunk->count + 1) {
    int old_capacity = chunk->capacity;
    chunk->capacity = GROW_CAPACITY(old_capacity);
    chunk->code =
        GROW_ARRAY(vm, uint8_t, chunk->code, old_capacity, chunk->capacity);
    chunk->lines =
        GROW_ARRAY(vm, int, chunk->lines, old_capacity, chunk->capacity);
  }

  chunk->code[chunk->count] = byte;
  chunk->lines[chunk->count] = line;
  chunk->count++;
}

int add_constant(VM* vm, Chunk* chunk, Value value) {
  push(vm, value);
  write_value_array(vm, &chunk->constants, value);
  pop(vm);
  return chunk->constants.count - 1;
}
