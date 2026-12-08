#include "vm.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

// Capture print output by running interpret and checking exit status only for
// arithmetic; smoke tests cover printed results. Here we just require OK.
static void expect_ok(VM* vm, const char* source, const char* label) {
  InterpretResult result = interpret(vm, source);
  if (result != INTERPRET_OK) {
    fprintf(stderr, "FAIL %s: interpret status %d\n", label, result);
    failures++;
  }
}

static void expect_compile_error(VM* vm, const char* source,
                                 const char* label) {
  InterpretResult result = interpret(vm, source);
  if (result != INTERPRET_COMPILE_ERROR) {
    fprintf(stderr, "FAIL %s: expected compile error, got %d\n", label, result);
    failures++;
  }
}

int main(void) {
  VM vm;
  init_vm(&vm);

  expect_ok(&vm, "print 1 + 2 * 3;", "precedence");
  expect_ok(&vm, "print (1 + 2) * 3;", "grouping");
  expect_ok(&vm, "var x = 10; print x;", "global");
  expect_ok(&vm, "{ var x = 1; print x; }", "local");
  expect_ok(&vm, "fun f() { return 42; } print f();", "call");
  expect_ok(&vm,
            "fun outer() { var x = 1; fun inner() { return x; } return inner; } "
            "print outer()();",
            "closure");
  expect_compile_error(&vm, "return 1;", "top-level return");

  free_vm(&vm);

  if (failures != 0) {
    return 1;
  }
  printf("test_vm_arith: ok\n");
  return 0;
}
