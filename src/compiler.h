#ifndef CLOX_COMPILER_H
#define CLOX_COMPILER_H

#include "heap.h"
#include "object.h"

// Emit session: current function nest and emit errors. Does not own the heap.
typedef struct Compiler Compiler;

ObjFunction* compile(Heap* heap, const char* source);
void mark_compiler_roots(Heap* heap);

#endif // CLOX_COMPILER_H
