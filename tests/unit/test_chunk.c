#include <stdio.h>

#include "chunk.h"
#include "vm.h"

static int failures = 0;

static void expect(bool cond, const char* label) {
  if (!cond) {
    fprintf(stderr, "FAIL %s\n", label);
    failures++;
  }
}

int main(void) {
  VM vm;
  init_vm(&vm);

  Chunk chunk;
  init_chunk(&chunk);
  int constant = add_constant(&vm.heap, &chunk, NUMBER_VAL(1.2));
  write_chunk(&vm.heap, &chunk, OP_CONSTANT, 123);
  write_chunk(&vm.heap, &chunk, (uint8_t)constant, 123);
  write_chunk(&vm.heap, &chunk, OP_RETURN, 123);

  expect(chunk.count == 3, "chunk count");
  expect(chunk.code[0] == OP_CONSTANT, "opcode");
  expect(chunk.lines[0] == 123, "line");
  expect(chunk.constants.count == 1, "constants");

  for (int i = 0; i < 20; i++) {
    write_chunk(&vm.heap, &chunk, OP_NIL, 7);
  }
  expect(chunk.count == 23, "chunk grew");
  expect(chunk.code[0] == OP_CONSTANT, "earlier opcode kept");
  expect(chunk.lines[22] == 7, "grown line");
  int second = add_constant(&vm.heap, &chunk, NUMBER_VAL(4.5));
  expect(second == 1, "second constant");
  expect(chunk.constants.count == 2, "constant grew");

  free_chunk(&vm.heap, &chunk);
  free_vm(&vm);

  if (failures != 0) {
    return 1;
  }
  printf("test_chunk: ok\n");
  return 0;
}
