#include "object.h"

#include "memory.h"
#include "table.h"
#include "vm.h"

#define ALLOCATE_OBJ(vm, type, object_type) \
  ((type*)allocate_object((vm), sizeof(type), object_type))

static Obj* allocate_object(VM* vm, size_t size, ObjType type) {
  Obj* object = (Obj*)reallocate(vm, nullptr, 0, size);
  object->type = type;
  object->is_marked = false;
  object->next = vm->objects;
  vm->objects = object;

#ifdef DEBUG_LOG_GC
  printf("%p allocate %zu for %d\n", (void*)object, size, type);
#endif

  return object;
}

ObjBoundMethod* new_bound_method(VM* vm, Value receiver, ObjClosure* method) {
  ObjBoundMethod* bound = ALLOCATE_OBJ(vm, ObjBoundMethod, OBJ_BOUND_METHOD);
  bound->receiver = receiver;
  bound->method = method;
  return bound;
}

ObjClass* new_class(VM* vm, ObjString* name) {
  ObjClass* klass = ALLOCATE_OBJ(vm, ObjClass, OBJ_CLASS);
  klass->name = name;
  init_table(&klass->methods);
  return klass;
}

ObjClosure* new_closure(VM* vm, ObjFunction* function) {
  ObjUpvalue** upvalues = ALLOCATE(vm, ObjUpvalue*, function->upvalue_count);
  for (int i = 0; i < function->upvalue_count; i++) {
    upvalues[i] = nullptr;
  }

  ObjClosure* closure = ALLOCATE_OBJ(vm, ObjClosure, OBJ_CLOSURE);
  closure->function = function;
  closure->upvalues = upvalues;
  closure->upvalue_count = function->upvalue_count;
  return closure;
}

ObjFunction* new_function(VM* vm) {
  ObjFunction* function = ALLOCATE_OBJ(vm, ObjFunction, OBJ_FUNCTION);
  function->arity = 0;
  function->upvalue_count = 0;
  function->name = nullptr;
  init_chunk(&function->chunk);
  return function;
}

ObjInstance* new_instance(VM* vm, ObjClass* klass) {
  ObjInstance* instance = ALLOCATE_OBJ(vm, ObjInstance, OBJ_INSTANCE);
  instance->klass = klass;
  init_table(&instance->fields);
  return instance;
}

ObjNative* new_native(VM* vm, NativeFn function) {
  ObjNative* native = ALLOCATE_OBJ(vm, ObjNative, OBJ_NATIVE);
  native->function = function;
  return native;
}

static ObjString* allocate_string(VM* vm, char* chars, int length,
                                  uint32_t hash) {
  ObjString* string = ALLOCATE_OBJ(vm, ObjString, OBJ_STRING);
  string->length = length;
  string->chars = chars;
  string->hash = hash;
  push(vm, OBJ_VAL(string));
  table_set(vm, &vm->strings, string, NIL_VAL);
  pop(vm);
  return string;
}

static uint32_t hash_string(const char* key, int length) {
  // FNV-1a — see https://en.wikipedia.org/wiki/Fowler–Noll–Vo_hash_function
  uint32_t hash = 2166136261u;
  for (int i = 0; i < length; i++) {
    hash ^= (uint8_t)key[i];
    hash *= 16777619u;
  }
  return hash;
}

ObjString* take_string(VM* vm, char* chars, int length) {
  uint32_t hash = hash_string(chars, length);
  ObjString* interned = table_find_string(&vm->strings, chars, length, hash);
  if (interned != nullptr) {
    FREE_ARRAY(vm, char, chars, length + 1);
    return interned;
  }
  return allocate_string(vm, chars, length, hash);
}

ObjString* copy_string(VM* vm, const char* chars, int length) {
  uint32_t hash = hash_string(chars, length);
  ObjString* interned = table_find_string(&vm->strings, chars, length, hash);
  if (interned != nullptr) {
    return interned;
  }

  char* heap_chars = ALLOCATE(vm, char, length + 1);
  memcpy(heap_chars, chars, (size_t)length);
  heap_chars[length] = '\0';
  return allocate_string(vm, heap_chars, length, hash);
}

ObjUpvalue* new_upvalue(VM* vm, Value* slot) {
  ObjUpvalue* upvalue = ALLOCATE_OBJ(vm, ObjUpvalue, OBJ_UPVALUE);
  upvalue->location = slot;
  upvalue->closed = NIL_VAL;
  upvalue->next = nullptr;
  return upvalue;
}

static void print_function(ObjFunction* function) {
  if (function->name == nullptr) {
    printf("<script>");
    return;
  }
  printf("<fn %s>", function->name->chars);
}

void print_object(Value value) {
  switch (OBJ_TYPE(value)) {
    case OBJ_BOUND_METHOD:
      print_function(AS_BOUND_METHOD(value)->method->function);
      break;
    case OBJ_CLASS:
      printf("%s", AS_CLASS(value)->name->chars);
      break;
    case OBJ_CLOSURE:
      print_function(AS_CLOSURE(value)->function);
      break;
    case OBJ_FUNCTION:
      print_function(AS_FUNCTION(value));
      break;
    case OBJ_INSTANCE:
      printf("%s instance", AS_INSTANCE(value)->klass->name->chars);
      break;
    case OBJ_NATIVE:
      printf("<native fn>");
      break;
    case OBJ_STRING:
      printf("%s", AS_CSTRING(value));
      break;
    case OBJ_UPVALUE:
      printf("upvalue");
      break;
  }
}
