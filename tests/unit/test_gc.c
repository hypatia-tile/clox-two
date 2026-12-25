#include "harness.h"
#include "memory.h"
#include "vm.h"

static void expect_ok(VM* vm, const char* source, const char* label) {
  expect_true(interpret(vm, source) == INTERPRET_OK, label);
}

int main(void) {
  VM vm;
  init_vm(&vm);

  expect_ok(&vm, "var kept = \"alive\";", "define kept");
  collect_garbage(&vm.heap);
  expect_ok(&vm, "if (kept != \"alive\") kept();", "global survives gc");

  expect_ok(&vm,
            "fun make() { var n = 7; fun get() { return n; } return get; } "
            "var closed = make();",
            "define closure");
  collect_garbage(&vm.heap);
  expect_ok(&vm, "if (closed() != 7) closed();", "closed upvalue survives gc");

  expect_ok(&vm,
            "class Box { init() { this.n = 3; } get() { return this.n; } } "
            "var box = Box();",
            "define instance");
  collect_garbage(&vm.heap);
  expect_ok(&vm, "if (box.get() != 3) box();",
            "instance and method survive gc");

  free_vm(&vm);
  return harness_result("test_gc");
}
