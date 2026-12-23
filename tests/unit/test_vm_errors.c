#include "harness.h"
#include "vm.h"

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

  expect_status(&vm, "{ var a = 1; var a = 2; }", INTERPRET_COMPILE_ERROR,
                "duplicate local");
  expect_status(&vm, "class A { init() { return 1; } }",
                INTERPRET_COMPILE_ERROR, "init value return");
  expect_status(&vm, "fun f() { return super.m; }", INTERPRET_COMPILE_ERROR,
                "super outside");
  expect_status(&vm, "class A { m() { return super.m; } }",
                INTERPRET_COMPILE_ERROR, "super without parent");
  expect_status(&vm, "class A < A {}", INTERPRET_COMPILE_ERROR, "self inherit");
  expect_status(&vm, "a + b = 1;", INTERPRET_COMPILE_ERROR, "bad assignment");
  expect_status(&vm, "print \"open", INTERPRET_COMPILE_ERROR,
                "unterminated string");
  expect_status(&vm, "print @;", INTERPRET_COMPILE_ERROR, "unexpected char");

  expect_status(&vm, "missing = 1;", INTERPRET_RUNTIME_ERROR,
                "assign undef global");
  expect_status(&vm, "var n = 1; n();", INTERPRET_RUNTIME_ERROR, "call number");
  expect_status(&vm, "fun f(a) {} f();", INTERPRET_RUNTIME_ERROR, "arity");
  expect_status(&vm, "print -true;", INTERPRET_RUNTIME_ERROR, "negate bool");
  expect_status(&vm, "print 1 < true;", INTERPRET_RUNTIME_ERROR,
                "compare bool");
  expect_status(&vm, "print 1.missing;", INTERPRET_RUNTIME_ERROR,
                "property on number");
  expect_status(&vm, "var n = 1; n.field = 2;", INTERPRET_RUNTIME_ERROR,
                "field on number");
  expect_status(&vm, "var n = 1; class A < n {}", INTERPRET_RUNTIME_ERROR,
                "superclass not class");
  expect_status(&vm, "class A {} A(1);", INTERPRET_RUNTIME_ERROR,
                "initless arity");
  expect_status(&vm, "class A {} print A().missing;", INTERPRET_RUNTIME_ERROR,
                "missing property");
  expect_status(&vm, "fun recurse() { recurse(); } recurse();",
                INTERPRET_RUNTIME_ERROR, "stack overflow");

  expect_status(&vm, "print 1;", INTERPRET_OK, "vm reusable after error");

  free_vm(&vm);
  return harness_result("test_vm_errors");
}
