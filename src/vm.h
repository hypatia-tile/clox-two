#ifndef CLOX_VM_H
#define CLOX_VM_H

#include "chunk.h"
#include "object.h"
#include "table.h"
#include "value.h"

#define FRAMES_MAX 64
#define STACK_MAX (FRAMES_MAX * UINT8_COUNT)

typedef struct {
  ObjClosure* closure;
  uint8_t* ip;
  Value* slots;
} CallFrame;

typedef struct VM {
  CallFrame frames[FRAMES_MAX];
  int frame_count;

  Value stack[STACK_MAX];
  Value* stack_top;

  Table globals;
  Table strings;
  ObjString* init_string;
  ObjUpvalue* open_upvalues;

  size_t bytes_allocated;
  size_t next_gc;

  Obj* objects;
  int gray_count;
  int gray_capacity;
  Obj** gray_stack;

  // EmitFun* GC root head while compile() runs; nullptr otherwise.
  // Owned by the Compiler session, not by the VM run loop.
  void* compiler_roots;
} VM;

typedef enum {
  INTERPRET_OK,
  INTERPRET_COMPILE_ERROR,
  INTERPRET_RUNTIME_ERROR,
} InterpretResult;

void init_vm(VM* vm);
void free_vm(VM* vm);
InterpretResult interpret(VM* vm, const char* source);
void push(VM* vm, Value value);
Value pop(VM* vm);

#endif // CLOX_VM_H
