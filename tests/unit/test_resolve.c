#include "resolve.h"

#include <stdio.h>

#include "parser.h"
#include "vm.h"

static int failures = 0;

static void expect(bool cond, const char* label) {
  if (!cond) {
    fprintf(stderr, "FAIL %s\n", label);
    failures++;
  }
}

int main(void) {
  init_vm();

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
  ast_free_program(&program);

  free_vm();

  if (failures != 0) {
    return 1;
  }
  printf("test_resolve: ok\n");
  return 0;
}
