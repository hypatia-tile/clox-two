#include "ast_alloc.h"

void* ast_reallocate(void* pointer, size_t old_size, size_t new_size) {
  (void)old_size;
  if (new_size == 0) {
    free(pointer);
    return nullptr;
  }
  void* result = realloc(pointer, new_size);
  if (result == nullptr) {
    fprintf(stderr, "clox: out of memory (AST)\n");
    exit(1);
  }
  return result;
}
