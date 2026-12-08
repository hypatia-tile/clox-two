#include "vm.h"

#include "harness.h"

static void expect_status(VM* vm, const char* source, InterpretResult want,
                          const char* label) {
  InterpretResult got = interpret(vm, source);
  expect_true(got == want, label);
}

int main(void) {
  VM vm;
  init_vm(&vm);

  expect_status(&vm, "return 1;", INTERPRET_COMPILE_ERROR, "top-level return");
  expect_status(&vm, "print (", INTERPRET_COMPILE_ERROR, "syntax");
  expect_status(&vm, "{ var a = a; }", INTERPRET_COMPILE_ERROR, "self-init");
  expect_status(&vm, "print missing;", INTERPRET_RUNTIME_ERROR, "undef global");
  expect_status(&vm, "print 1 + true;", INTERPRET_RUNTIME_ERROR, "type error");
  expect_status(&vm, "fun f() { return this; }", INTERPRET_COMPILE_ERROR,
                "this outside class");
  expect_status(&vm,
                "class A {} class B < A { speak() { return super.x; } } "
                "print B().speak();",
                INTERPRET_RUNTIME_ERROR, "missing super method");

  free_vm(&vm);
  return harness_result("test_vm_errors");
}
