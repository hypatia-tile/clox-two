#include "memory.h"

#include "compiler.h"
#include "object.h"
#include "table.h"
#include "vm.h"

#ifdef DEBUG_LOG_GC
#include <stdio.h>
#endif

#define GC_HEAP_GROW_FACTOR 2

void* reallocate(VM* vm, void* pointer, size_t old_size, size_t new_size) {
  vm->bytes_allocated += new_size - old_size;
  if (new_size > old_size) {
#ifdef DEBUG_STRESS_GC
    collect_garbage(vm);
#else
    if (vm->bytes_allocated > vm->next_gc) {
      collect_garbage(vm);
    }
#endif
  }

  if (new_size == 0) {
    free(pointer);
    return nullptr;
  }

  void* result = realloc(pointer, new_size);
  if (result == nullptr) {
    fprintf(stderr, "clox: out of memory\n");
    exit(1);
  }
  return result;
}

void mark_object(VM* vm, Obj* object) {
  if (object == nullptr) {
    return;
  }
  if (object->is_marked) {
    return;
  }

#ifdef DEBUG_LOG_GC
  printf("%p mark ", (void*)object);
  print_value(OBJ_VAL(object));
  printf("\n");
#endif

  object->is_marked = true;

  if (vm->gray_capacity < vm->gray_count + 1) {
    vm->gray_capacity = GROW_CAPACITY(vm->gray_capacity);
    vm->gray_stack = (Obj**)realloc(vm->gray_stack,
                                    sizeof(Obj*) * (size_t)vm->gray_capacity);
    if (vm->gray_stack == nullptr) {
      exit(1);
    }
  }

  vm->gray_stack[vm->gray_count++] = object;
}

void mark_value(VM* vm, Value value) {
  if (IS_OBJ(value)) {
    mark_object(vm, AS_OBJ(value));
  }
}

static void mark_array(VM* vm, ValueArray* array) {
  for (int i = 0; i < array->count; i++) {
    mark_value(vm, array->values[i]);
  }
}

static void blacken_object(VM* vm, Obj* object) {
#ifdef DEBUG_LOG_GC
  printf("%p blacken ", (void*)object);
  print_value(OBJ_VAL(object));
  printf("\n");
#endif

  switch (object->type) {
    case OBJ_BOUND_METHOD: {
      ObjBoundMethod* bound = (ObjBoundMethod*)object;
      mark_value(vm, bound->receiver);
      mark_object(vm, (Obj*)bound->method);
      break;
    }
    case OBJ_CLASS: {
      ObjClass* klass = (ObjClass*)object;
      mark_object(vm, (Obj*)klass->name);
      mark_table(vm, &klass->methods);
      break;
    }
    case OBJ_CLOSURE: {
      ObjClosure* closure = (ObjClosure*)object;
      mark_object(vm, (Obj*)closure->function);
      for (int i = 0; i < closure->upvalue_count; i++) {
        mark_object(vm, (Obj*)closure->upvalues[i]);
      }
      break;
    }
    case OBJ_FUNCTION: {
      ObjFunction* function = (ObjFunction*)object;
      mark_object(vm, (Obj*)function->name);
      mark_array(vm, &function->chunk.constants);
      break;
    }
    case OBJ_INSTANCE: {
      ObjInstance* instance = (ObjInstance*)object;
      mark_object(vm, (Obj*)instance->klass);
      mark_table(vm, &instance->fields);
      break;
    }
    case OBJ_UPVALUE:
      mark_value(vm, ((ObjUpvalue*)object)->closed);
      break;
    case OBJ_NATIVE:
    case OBJ_STRING:
      break;
  }
}

static void free_object(VM* vm, Obj* object) {
#ifdef DEBUG_LOG_GC
  printf("%p free type %d\n", (void*)object, object->type);
#endif

  switch (object->type) {
    case OBJ_BOUND_METHOD:
      FREE(vm, ObjBoundMethod, object);
      break;
    case OBJ_CLASS: {
      ObjClass* klass = (ObjClass*)object;
      free_table(vm, &klass->methods);
      FREE(vm, ObjClass, object);
      break;
    }
    case OBJ_CLOSURE: {
      ObjClosure* closure = (ObjClosure*)object;
      FREE_ARRAY(vm, ObjUpvalue*, closure->upvalues, closure->upvalue_count);
      FREE(vm, ObjClosure, object);
      break;
    }
    case OBJ_FUNCTION: {
      ObjFunction* function = (ObjFunction*)object;
      free_chunk(vm, &function->chunk);
      FREE(vm, ObjFunction, object);
      break;
    }
    case OBJ_INSTANCE: {
      ObjInstance* instance = (ObjInstance*)object;
      free_table(vm, &instance->fields);
      FREE(vm, ObjInstance, object);
      break;
    }
    case OBJ_NATIVE:
      FREE(vm, ObjNative, object);
      break;
    case OBJ_STRING: {
      ObjString* string = (ObjString*)object;
      FREE_ARRAY(vm, char, string->chars, string->length + 1);
      FREE(vm, ObjString, object);
      break;
    }
    case OBJ_UPVALUE:
      FREE(vm, ObjUpvalue, object);
      break;
  }
}

static void mark_roots(VM* vm) {
  for (Value* slot = vm->stack; slot < vm->stack_top; slot++) {
    mark_value(vm, *slot);
  }

  for (int i = 0; i < vm->frame_count; i++) {
    mark_object(vm, (Obj*)vm->frames[i].closure);
  }

  for (ObjUpvalue* upvalue = vm->open_upvalues; upvalue != nullptr;
       upvalue = upvalue->next) {
    mark_object(vm, (Obj*)upvalue);
  }

  mark_table(vm, &vm->globals);
  mark_compiler_roots(vm);
  mark_object(vm, (Obj*)vm->init_string);
}

static void trace_references(VM* vm) {
  while (vm->gray_count > 0) {
    Obj* object = vm->gray_stack[--vm->gray_count];
    blacken_object(vm, object);
  }
}

static void sweep(VM* vm) {
  Obj* previous = nullptr;
  Obj* object = vm->objects;
  while (object != nullptr) {
    if (object->is_marked) {
      object->is_marked = false;
      previous = object;
      object = object->next;
    } else {
      Obj* unreached = object;
      object = object->next;
      if (previous != nullptr) {
        previous->next = object;
      } else {
        vm->objects = object;
      }
      free_object(vm, unreached);
    }
  }
}

void collect_garbage(VM* vm) {
#ifdef DEBUG_LOG_GC
  printf("-- gc begin\n");
  size_t before = vm->bytes_allocated;
#endif

  mark_roots(vm);
  trace_references(vm);
  table_remove_white(vm, &vm->strings);
  sweep(vm);

  vm->next_gc = vm->bytes_allocated * GC_HEAP_GROW_FACTOR;

#ifdef DEBUG_LOG_GC
  printf("-- gc end\n");
  printf("   collected %zu bytes (from %zu to %zu) next at %zu\n",
         before - vm->bytes_allocated, before, vm->bytes_allocated,
         vm->next_gc);
#endif
}

void free_objects(VM* vm) {
  Obj* object = vm->objects;
  while (object != nullptr) {
    Obj* next = object->next;
    free_object(vm, object);
    object = next;
  }
  free(vm->gray_stack);
}
