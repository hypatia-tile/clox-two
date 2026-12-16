#include "object.h"

#include "memory.h"
#include "table.h"

#define ALLOCATE_OBJ(heap, type, object_type) \
  ((type*)allocate_object((heap), sizeof(type), object_type))

static Obj* allocate_object(Heap* heap, size_t size, ObjType type) {
  Obj* object = (Obj*)reallocate(heap, nullptr, 0, size);
  object->type = type;
  object->is_marked = false;
  object->next = heap->objects;
  heap->objects = object;

#ifdef DEBUG_LOG_GC
  printf("%p allocate %zu for %d\n", (void*)object, size, type);
#endif

  return object;
}

ObjBoundMethod* new_bound_method(Heap* heap, Value receiver,
                                 ObjClosure* method) {
  ObjBoundMethod* bound = ALLOCATE_OBJ(heap, ObjBoundMethod, OBJ_BOUND_METHOD);
  bound->receiver = receiver;
  bound->method = method;
  return bound;
}

ObjClass* new_class(Heap* heap, ObjString* name) {
  ObjClass* klass = ALLOCATE_OBJ(heap, ObjClass, OBJ_CLASS);
  klass->name = name;
  init_table(&klass->methods);
  return klass;
}

ObjClosure* new_closure(Heap* heap, ObjFunction* function) {
  ObjUpvalue** upvalues = ALLOCATE(heap, ObjUpvalue*, function->upvalue_count);
  for (int i = 0; i < function->upvalue_count; i++) {
    upvalues[i] = nullptr;
  }

  ObjClosure* closure = ALLOCATE_OBJ(heap, ObjClosure, OBJ_CLOSURE);
  closure->function = function;
  closure->upvalues = upvalues;
  closure->upvalue_count = function->upvalue_count;
  return closure;
}

ObjFunction* new_function(Heap* heap) {
  ObjFunction* function = ALLOCATE_OBJ(heap, ObjFunction, OBJ_FUNCTION);
  function->arity = 0;
  function->upvalue_count = 0;
  function->name = nullptr;
  init_chunk(&function->chunk);
  return function;
}

ObjInstance* new_instance(Heap* heap, ObjClass* klass) {
  ObjInstance* instance = ALLOCATE_OBJ(heap, ObjInstance, OBJ_INSTANCE);
  instance->klass = klass;
  init_table(&instance->fields);
  return instance;
}

ObjNative* new_native(Heap* heap, NativeFn function) {
  ObjNative* native = ALLOCATE_OBJ(heap, ObjNative, OBJ_NATIVE);
  native->function = function;
  return native;
}

static ObjString* allocate_string(Heap* heap, char* chars, int length,
                                  uint32_t hash) {
  ObjString* string = ALLOCATE_OBJ(heap, ObjString, OBJ_STRING);
  string->length = length;
  string->chars = chars;
  string->hash = hash;
  heap_push_temp(heap, OBJ_VAL(string));
  table_set(heap, &heap->strings, string, NIL_VAL);
  heap_pop_temp(heap);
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

ObjString* take_string(Heap* heap, char* chars, int length) {
  uint32_t hash = hash_string(chars, length);
  ObjString* interned = table_find_string(&heap->strings, chars, length, hash);
  if (interned != nullptr) {
    FREE_ARRAY(heap, char, chars, length + 1);
    return interned;
  }
  return allocate_string(heap, chars, length, hash);
}

ObjString* copy_string(Heap* heap, const char* chars, int length) {
  uint32_t hash = hash_string(chars, length);
  ObjString* interned = table_find_string(&heap->strings, chars, length, hash);
  if (interned != nullptr) {
    return interned;
  }

  char* heap_chars = ALLOCATE(heap, char, length + 1);
  memcpy(heap_chars, chars, (size_t)length);
  heap_chars[length] = '\0';
  return allocate_string(heap, heap_chars, length, hash);
}

ObjUpvalue* new_upvalue(Heap* heap, Value* slot) {
  ObjUpvalue* upvalue = ALLOCATE_OBJ(heap, ObjUpvalue, OBJ_UPVALUE);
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
