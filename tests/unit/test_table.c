#include "table.h"

#include "harness.h"
#include "object.h"
#include "vm.h"

int main(void) {
  VM vm;
  init_vm(&vm);

  Table table;
  init_table(&table);

  ObjString* key_a = copy_string(&vm.heap, "a", 1);
  // Keep interned keys reachable: the intern table is not a GC root.
  push(&vm, OBJ_VAL(key_a));
  ObjString* key_b = copy_string(&vm.heap, "b", 1);
  push(&vm, OBJ_VAL(key_b));

  expect_true(table_set(&vm.heap, &table, key_a, NUMBER_VAL(1)), "insert a");
  expect_true(table_set(&vm.heap, &table, key_b, NUMBER_VAL(2)), "insert b");
  expect_true(!table_set(&vm.heap, &table, key_a, NUMBER_VAL(3)), "update a");

  Value got;
  expect_true(table_get(&table, key_a, &got), "get a");
  expect_true(IS_NUMBER(got) && AS_NUMBER(got) == 3, "a==3");
  expect_true(table_get(&table, key_b, &got), "get b");
  expect_true(IS_NUMBER(got) && AS_NUMBER(got) == 2, "b==2");

  expect_true(table_delete(&table, key_b), "delete b");
  expect_true(!table_get(&table, key_b, &got), "b gone");

  // Interning: equal contents share one ObjString.
  ObjString* again = copy_string(&vm.heap, "a", 1);
  expect_true(again == key_a, "interned");

  pop(&vm);
  pop(&vm);
  free_table(&vm.heap, &table);
  free_vm(&vm);
  return harness_result("test_table");
}
