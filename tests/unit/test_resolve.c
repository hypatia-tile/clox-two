#include "resolve.h"

#include <stdio.h>

#include "parser.h"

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
  ast_free_program(&program);

  // Self-init: can't read local in its own initializer.
  expect(parse("{ var a = a; }", &program), "parse self-init");
  expect(!resolve(&program), "resolve self-init fails");
  ast_free_program(&program);

  // Duplicate local in the same scope.
  expect(parse("{ var a = 1; var a = 2; }", &program), "parse dup");
  expect(!resolve(&program), "resolve dup fails");
  ast_free_program(&program);

  if (failures != 0) {
    return 1;
  }
  printf("test_resolve: ok\n");
  return 0;
}
