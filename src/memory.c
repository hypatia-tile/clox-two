#include "memory.h"

#include "compiler.h"
#include "object.h"
#include "table.h"

#ifdef DEBUG_LOG_GC
#include <stdio.h>
#endif

#define GC_HEAP_GROW_FACTOR 2

void* reallocate(Heap* heap, void* pointer, size_t old_size, size_t new_size) {
  heap->bytes_allocated += new_size - old_size;
  if (new_size > old_size) {
#ifdef DEBUG_STRESS_GC
    collect_garbage(heap);
#else
    if (heap->bytes_allocated > heap->next_gc) {
      collect_garbage(heap);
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

void mark_object(Heap* heap, Obj* object) {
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

  if (heap->gray_capacity < heap->gray_count + 1) {
    heap->gray_capacity = GROW_CAPACITY(heap->gray_capacity);
    heap->gray_stack = (Obj**)realloc(heap->gray_stack,
                                      sizeof(Obj*) * (size_t)heap->gray_capacity);
    if (heap->gray_stack == nullptr) {
      exit(1);
    }
  }

  heap->gray_stack[heap->gray_count++] = object;
}

void mark_value(Heap* heap, Value value) {
  if (IS_OBJ(value)) {
    mark_object(heap, AS_OBJ(value));
  }
}

static void mark_array(Heap* heap, ValueArray* array) {
  for (int i = 0; i < array->count; i++) {
    mark_value(heap, array->values[i]);
  }
}

static void blacken_object(Heap* heap, Obj* object) {
#ifdef DEBUG_LOG_GC
  printf("%p blacken ", (void*)object);
  print_value(OBJ_VAL(object));
  printf("\n");
#endif

  switch (object->type) {
    case OBJ_BOUND_METHOD: {
      ObjBoundMethod* bound = (ObjBoundMethod*)object;
      mark_value(heap, bound->receiver);
      mark_object(heap, (Obj*)bound->method);
      break;
    }
    case OBJ_CLASS: {
      ObjClass* klass = (ObjClass*)object;
      mark_object(heap, (Obj*)klass->name);
      mark_table(heap, &klass->methods);
      break;
    }
    case OBJ_CLOSURE: {
      ObjClosure* closure = (ObjClosure*)object;
      mark_object(heap, (Obj*)closure->function);
      for (int i = 0; i < closure->upvalue_count; i++) {
        mark_object(heap, (Obj*)closure->upvalues[i]);
      }
      break;
    }
    case OBJ_FUNCTION: {
      ObjFunction* function = (ObjFunction*)object;
      mark_object(heap, (Obj*)function->name);
      mark_array(heap, &function->chunk.constants);
      break;
    }
    case OBJ_INSTANCE: {
      ObjInstance* instance = (ObjInstance*)object;
      mark_object(heap, (Obj*)instance->klass);
      mark_table(heap, &instance->fields);
      break;
    }
    case OBJ_UPVALUE:
      mark_value(heap, ((ObjUpvalue*)object)->closed);
      break;
    case OBJ_NATIVE:
    case OBJ_STRING:
      break;
  }
}

static void free_object(Heap* heap, Obj* object) {
#ifdef DEBUG_LOG_GC
  printf("%p free type %d\n", (void*)object, object->type);
#endif

  switch (object->type) {
    case OBJ_BOUND_METHOD:
      FREE(heap, ObjBoundMethod, object);
      break;
    case OBJ_CLASS: {
      ObjClass* klass = (ObjClass*)object;
      free_table(heap, &klass->methods);
      FREE(heap, ObjClass, object);
      break;
    }
    case OBJ_CLOSURE: {
      ObjClosure* closure = (ObjClosure*)object;
      FREE_ARRAY(heap, ObjUpvalue*, closure->upvalues, closure->upvalue_count);
      FREE(heap, ObjClosure, object);
      break;
    }
    case OBJ_FUNCTION: {
      ObjFunction* function = (ObjFunction*)object;
      free_chunk(heap, &function->chunk);
      FREE(heap, ObjFunction, object);
      break;
    }
    case OBJ_INSTANCE: {
      ObjInstance* instance = (ObjInstance*)object;
      free_table(heap, &instance->fields);
      FREE(heap, ObjInstance, object);
      break;
    }
    case OBJ_NATIVE:
      FREE(heap, ObjNative, object);
      break;
    case OBJ_STRING: {
      ObjString* string = (ObjString*)object;
      FREE_ARRAY(heap, char, string->chars, string->length + 1);
      FREE(heap, ObjString, object);
      break;
    }
    case OBJ_UPVALUE:
      FREE(heap, ObjUpvalue, object);
      break;
  }
}

static void mark_heap_roots(Heap* heap) {
  for (int i = 0; i < heap->temp_root_count; i++) {
    mark_value(heap, heap->temp_roots[i]);
  }
  mark_compiler_roots(heap);
  if (heap->mark_roots != nullptr) {
    heap->mark_roots(heap, heap->roots_ctx);
  }
}

static void trace_references(Heap* heap) {
  while (heap->gray_count > 0) {
    Obj* object = heap->gray_stack[--heap->gray_count];
    blacken_object(heap, object);
  }
}

static void sweep(Heap* heap) {
  Obj* previous = nullptr;
  Obj* object = heap->objects;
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
        heap->objects = object;
      }
      free_object(heap, unreached);
    }
  }
}

void collect_garbage(Heap* heap) {
#ifdef DEBUG_LOG_GC
  printf("-- gc begin\n");
  size_t before = heap->bytes_allocated;
#endif

  mark_heap_roots(heap);
  trace_references(heap);
  table_remove_white(heap, &heap->strings);
  sweep(heap);

  heap->next_gc = heap->bytes_allocated * GC_HEAP_GROW_FACTOR;

#ifdef DEBUG_LOG_GC
  printf("-- gc end\n");
  printf("   collected %zu bytes (from %zu to %zu) next at %zu\n",
         before - heap->bytes_allocated, before, heap->bytes_allocated,
         heap->next_gc);
#endif
}

void free_objects(Heap* heap) {
  Obj* object = heap->objects;
  while (object != nullptr) {
    Obj* next = object->next;
    free_object(heap, object);
    object = next;
  }
  heap->objects = nullptr;
  free(heap->gray_stack);
  heap->gray_stack = nullptr;
  heap->gray_count = 0;
  heap->gray_capacity = 0;
}
