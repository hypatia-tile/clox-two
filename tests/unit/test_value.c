#include <stdio.h>

#include "memory.h"
#include "object.h"
#include "value.h"
#include "vm.h"

static int failures = 0;

static void expect(bool cond, const char* label) {
  if (!cond) {
    fprintf(stderr, "FAIL %s\n", label);
    failures++;
  }
}

int main(void) {
  VM vm;
  init_vm(&vm);

  expect(values_equal(NUMBER_VAL(1.5), NUMBER_VAL(1.5)), "number equal");
  expect(!values_equal(NUMBER_VAL(1.0), NUMBER_VAL(2.0)), "number unequal");
  expect(values_equal(NIL_VAL, NIL_VAL), "nil equal");
  expect(values_equal(BOOL_VAL(true), BOOL_VAL(true)), "bool equal");
  expect(!values_equal(BOOL_VAL(true), BOOL_VAL(false)), "bool unequal");
  expect(!values_equal(NIL_VAL, BOOL_VAL(false)), "nil is not false");
  expect(!values_equal(NUMBER_VAL(1), BOOL_VAL(true)), "number is not bool");

  ObjString* left = copy_string(&vm.heap, "same", 4);
  push(&vm, OBJ_VAL(left));
  ObjString* right = copy_string(&vm.heap, "same", 4);
  push(&vm, OBJ_VAL(right));
  expect(left == right, "interned strings share identity");
  expect(values_equal(OBJ_VAL(left), OBJ_VAL(right)), "string equal");
  pop(&vm);
  pop(&vm);

  ValueArray array;
  init_value_array(&array);
  write_value_array(&vm.heap, &array, NUMBER_VAL(42));
  expect(array.count == 1, "array count");
  expect(AS_NUMBER(array.values[0]) == 42, "array value");
  free_value_array(&vm.heap, &array);

  free_vm(&vm);

  if (failures != 0) {
    return 1;
  }
  printf("test_value: ok\n");
  return 0;
}
