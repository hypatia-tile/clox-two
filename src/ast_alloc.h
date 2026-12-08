#ifndef CLOX_AST_ALLOC_H
#define CLOX_AST_ALLOC_H

#include "common.h"

// Frontend-only allocator (not GC / not VM). See docs/FAQ.md.
void* ast_reallocate(void* pointer, size_t old_size, size_t new_size);

#define AST_ALLOCATE(type, count) \
  ((type*)ast_reallocate(nullptr, 0, sizeof(type) * (size_t)(count)))

#define AST_FREE(type, pointer) ast_reallocate((pointer), sizeof(type), 0)

#define AST_GROW_ARRAY(type, pointer, old_count, new_count) \
  ((type*)ast_reallocate(                                   \
      (pointer),                                            \
      sizeof(type) * (size_t)(old_count),                   \
      sizeof(type) * (size_t)(new_count)))

#define AST_FREE_ARRAY(type, pointer, old_count) \
  ast_reallocate((pointer), sizeof(type) * (size_t)(old_count), 0)

#endif // CLOX_AST_ALLOC_H
