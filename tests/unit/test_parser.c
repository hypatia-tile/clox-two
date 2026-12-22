#include <stdint.h>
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
  expect(parse("print 1 + 2;", &program), "parse ok");
  expect(program.count == 1, "one stmt");
  expect(program.statements[0]->type == STMT_PRINT, "print stmt");
  Expr* expr = program.statements[0]->as.print.expression;
  expect(expr->type == EXPR_BINARY, "binary");
  expect(expr->as.binary.op == TOKEN_PLUS, "plus");
  expect(((uintptr_t)expr % alignof(max_align_t)) == 0, "expr aligned");
  ast_free_program(&program);

  expect(!parse("print (", &program), "parse fail");

  expect(parse("fun add(a, b) { return a + b; }", &program), "fun parse");
  expect(program.statements[0]->type == STMT_FUNCTION, "fun stmt");
  expect(program.statements[0]->as.function.param_count == 2, "params");
  ast_free_program(&program);

  if (failures != 0) {
    return 1;
  }
  printf("test_parser: ok\n");
  return 0;
}
