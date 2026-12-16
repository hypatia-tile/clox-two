#ifndef CLOX_COMPILER_H
#define CLOX_COMPILER_H

#include "object.h"
#include "vm.h"

// Emit session: current function nest and emit errors. Does not own the VM.
typedef struct Compiler Compiler;

ObjFunction* compile(VM* vm, const char* source);
void mark_compiler_roots(VM* vm);

#endif // CLOX_COMPILER_H
