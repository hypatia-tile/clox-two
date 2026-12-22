#include <stdio.h>

#include "parser.h"
#include "resolve.h"

static int failures = 0;

static void expect(bool cond, const char* label) {
  if (!cond) {
    fprintf(stderr, "FAIL %s\n", label);
    failures++;
  }
}

int main(void) {
  AstProgram program = {0};
  expect(parse("{ var a = 1; print a; }", &program), "parse");
  expect(resolve(&program), "resolve");
  Stmt* block = program.statements[0];
  expect(block->type == STMT_BLOCK, "block");
  Stmt* print = block->as.block.statements[1];
  Expr* var = print->as.print.expression;
  expect(var->type == EXPR_VARIABLE, "var expr");
  expect(var->resolve.kind == RESOLVE_LOCAL, "local");
  // slot 0 reserved; `a` is slot 1
  expect(var->resolve.index == 1, "slot");
  ast_free_program(&program);

  expect(parse("print a;", &program), "parse global");
  expect(resolve(&program), "resolve global");
  expect(program.statements[0]->as.print.expression->resolve.kind ==
             RESOLVE_GLOBAL,
         "global kind");
  expect(program.statements[0]->as.print.expression->resolve.index ==
             RESOLVE_INDEX_NONE,
         "global index unused");
  ast_free_program(&program);

  expect(parse("var a = 1;", &program), "parse global var");
  expect(resolve(&program), "resolve global var");
  expect(program.statements[0]->as.var.binding.slot == LOCAL_SLOT_NONE,
         "global var unbound");
  ast_free_program(&program);

  expect(parse("fun add(a) { return a; }", &program), "parse params");
  Stmt* fun = program.statements[0];
  expect(fun->as.function.param_bindings[0].slot == LOCAL_SLOT_NONE,
         "param unbound before resolve");
  expect(fun->as.function.param_bindings[1].slot == LOCAL_SLOT_NONE,
         "unused param slot unbound");
  expect(resolve(&program), "resolve params");
  expect(fun->as.function.callee.slot == 0, "callee slot");
  expect(fun->as.function.param_bindings[0].slot == 1, "param slot");
  expect(fun->as.function.param_bindings[1].slot == LOCAL_SLOT_NONE,
         "unused param stays unbound");
  ast_free_program(&program);

  expect(parse("{ var a = 1; print a; fun f() { return a; } }", &program),
         "parse capture after use");
  expect(resolve(&program), "resolve capture after use");
  Stmt* captured_block = program.statements[0];
  Stmt* captured_var = captured_block->as.block.statements[0];
  expect(captured_var->type == STMT_VAR, "captured var");
  expect(captured_var->as.var.binding.slot == 1, "captured slot");
  expect(captured_var->as.var.binding.is_captured, "use then capture");
  ast_free_program(&program);

  expect(parse("{ var a = 1; print a; }", &program), "parse uncaptured");
  expect(resolve(&program), "resolve uncaptured");
  Stmt* plain_var = program.statements[0]->as.block.statements[0];
  expect(!plain_var->as.var.binding.is_captured, "uncaptured local");
  ast_free_program(&program);

  expect(
      parse("{ fun countdown(n) { if (n > 1) countdown(n - 1); } }", &program),
      "parse recursive local");
  expect(resolve(&program), "resolve recursive local");
  Stmt* recursive = program.statements[0]->as.block.statements[0];
  expect(recursive->type == STMT_FUNCTION, "recursive fun");
  expect(recursive->as.function.binding.is_captured, "recursive name captured");
  ast_free_program(&program);

  expect(parse("class A {} class B < A {}", &program), "parse unused super");
  expect(resolve(&program), "resolve unused super");
  Stmt* subclass = program.statements[1];
  expect(subclass->type == STMT_CLASS, "subclass");
  expect(subclass->as.class_.super_binding.is_captured, "super captured");
  ast_free_program(&program);

  if (failures != 0) {
    return 1;
  }
  printf("test_resolve: ok\n");
  return 0;
}
