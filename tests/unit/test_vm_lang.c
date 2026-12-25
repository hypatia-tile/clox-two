#include "harness.h"
#include "vm.h"

static void expect_ok(VM* vm, const char* source, const char* label) {
  expect_true(interpret(vm, source) == INTERPRET_OK, label);
}

int main(void) {
  VM vm;
  init_vm(&vm);

  expect_ok(&vm, "print \"a\" + \"b\";", "concat");
  expect_ok(&vm, "print true and false or true;", "logical");
  expect_ok(&vm, "var kept = 1;", "define global");
  expect_ok(&vm, "print kept;", "repl keeps global");
  expect_ok(&vm,
            "fun f(n) { if (n == 0) return 1; return n * f(n - 1); } "
            "print f(5);",
            "recursion");
  expect_ok(&vm,
            "fun make() { var x = 0; fun inc() { x = x + 1; return x; } "
            "return inc; } var a = make(); var b = make(); "
            "print a(); print a(); print b();",
            "closure isolation");
  expect_ok(&vm,
            "var f; { fun countdown(n) { if (n > 1) countdown(n - 1); } "
            "f = countdown; } fun callIt(fn) { fn(3); } callIt(f);",
            "escaped recursive local");
  expect_ok(&vm,
            "class Counter { init() { this.n = 0; } bump() { this.n = this.n + "
            "1; return this.n; } } var c = Counter(); print c.bump(); print "
            "c.bump();",
            "methods");
  expect_ok(&vm,
            "class A { greet() { return \"A\"; } } "
            "class B < A { greet() { return \"B\" + super.greet(); } } "
            "print B().greet();",
            "super");

  free_vm(&vm);
  return harness_result("test_vm_lang");
}
