#ifndef CLOX_VM_H
#define CLOX_VM_H

#include "chunk.h"
#include "heap.h"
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
  Heap heap;

  CallFrame frames[FRAMES_MAX];
  int frame_count;

  Value stack[STACK_MAX];
  Value* stack_top;

  Table globals;
  ObjString* init_string;
  ObjUpvalue* open_upvalues;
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
