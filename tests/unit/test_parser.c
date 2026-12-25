#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "parser.h"

static int failures = 0;

static void expect(bool cond, const char* label) {
  if (!cond) {
    fprintf(stderr, "FAIL %s\n", label);
    failures++;
  }
}

static bool aligned(const void* pointer) {
  return ((uintptr_t)pointer % alignof(max_align_t)) == 0;
}

static Expr* print_expr(AstProgram* program) {
  return program->statements[0]->as.print.expression;
}

int main(void) {
  AstProgram program = {0};
  expect(parse("print 1 + 2;", &program), "parse ok");
  expect(program.count == 1, "one stmt");
  expect(program.statements[0]->type == STMT_PRINT, "print stmt");
  Expr* expr = print_expr(&program);
  expect(expr->type == EXPR_BINARY, "binary");
  expect(expr->as.binary.op == TOKEN_PLUS, "plus");
  expect(aligned(expr), "expr aligned");
  expect(aligned(program.statements[0]), "stmt aligned");
  ast_free_program(&program);

  expect(!parse("print (", &program), "parse fail");
  expect(parse("print 1;", &program), "parse after failure");
  ast_free_program(&program);

  expect(parse("fun add(a, b) { return a + b; }", &program), "fun parse");
  expect(program.statements[0]->type == STMT_FUNCTION, "fun stmt");
  expect(program.statements[0]->as.function.param_count == 2, "params");
  ast_free_program(&program);

  expect(parse("print a + b + c;", &program), "left assoc parse");
  Expr* top = print_expr(&program);
  expect(top->type == EXPR_BINARY && top->as.binary.op == TOKEN_PLUS,
         "top plus");
  expect(top->as.binary.left->type == EXPR_BINARY, "left grouped");
  expect(top->as.binary.right->type == EXPR_VARIABLE, "right c");
  ast_free_program(&program);

  expect(parse("print 1 + 2 * 3;", &program), "precedence parse");
  Expr* plus = print_expr(&program);
  expect(plus->as.binary.op == TOKEN_PLUS, "plus outside");
  expect(plus->as.binary.right->type == EXPR_BINARY, "star inside");
  expect(plus->as.binary.right->as.binary.op == TOKEN_STAR, "star op");
  ast_free_program(&program);

  expect(parse("a = b = 1;", &program), "assign parse");
  Expr* assign = program.statements[0]->as.expression.expression;
  expect(assign->type == EXPR_ASSIGN, "assign");
  expect(assign->as.assign.value->type == EXPR_ASSIGN, "right assign");
  ast_free_program(&program);

  expect(parse("print !-1;", &program), "unary parse");
  Expr* bang = print_expr(&program);
  expect(bang->type == EXPR_UNARY && bang->as.unary.op == TOKEN_BANG, "bang");
  expect(bang->as.unary.right->type == EXPR_UNARY, "negate");
  ast_free_program(&program);

  expect(parse("print true and false or true;", &program), "logical parse");
  Expr* logic = print_expr(&program);
  expect(logic->type == EXPR_LOGICAL && logic->as.logical.op == TOKEN_OR,
         "or outside");
  expect(logic->as.logical.left->as.logical.op == TOKEN_AND, "and inside");
  ast_free_program(&program);

  expect(parse("print pair.sum(1);", &program), "call parse");
  Expr* call = print_expr(&program);
  expect(call->type == EXPR_CALL, "call");
  expect(call->as.call.callee->type == EXPR_GET, "get callee");
  expect(call->as.call.arg_count == 1, "one arg");
  ast_free_program(&program);

  expect(parse("pair.left = 1;", &program), "set parse");
  expect(program.statements[0]->as.expression.expression->type == EXPR_SET,
         "set");
  ast_free_program(&program);

  expect(parse("if (true) print 1; else print 2;", &program), "if parse");
  expect(program.statements[0]->type == STMT_IF, "if");
  expect(program.statements[0]->as.if_.else_branch != nullptr, "else");
  ast_free_program(&program);

  expect(parse("while (false) print 1;", &program), "while parse");
  expect(program.statements[0]->type == STMT_WHILE, "while");
  ast_free_program(&program);

  expect(parse("for (var i = 0; i < 1; i = i + 1) print i;", &program),
         "for parse");
  Stmt* for_block = program.statements[0];
  expect(for_block->type == STMT_BLOCK, "for block");
  expect(for_block->as.block.statements[0]->type == STMT_VAR, "for var");
  Stmt* while_stmt = for_block->as.block.statements[1];
  expect(while_stmt->type == STMT_WHILE, "for while");
  expect(while_stmt->as.while_.body->type == STMT_BLOCK, "for increment block");
  ast_free_program(&program);

  expect(parse("for (;;) print 1;", &program), "empty for parse");
  Stmt* empty_for = program.statements[0];
  expect(empty_for->type == STMT_WHILE, "empty for is while");
  expect(empty_for->as.while_.condition->type == EXPR_LITERAL, "missing cond");
  expect(empty_for->as.while_.condition->as.literal.kind == LIT_BOOL,
         "missing cond true");
  ast_free_program(&program);

  expect(parse("class Doughnut {}", &program), "class parse");
  expect(program.statements[0]->type == STMT_CLASS, "class");
  expect(program.statements[0]->as.class_.superclass == nullptr, "no super");
  ast_free_program(&program);

  expect(parse("class BostonCream < Doughnut {}", &program), "subclass parse");
  expect(program.statements[0]->as.class_.superclass != nullptr, "superclass");
  ast_free_program(&program);

  expect(!parse("print 1", &program), "missing semicolon");
  expect(!parse("a + b = 1;", &program), "invalid assignment");
  expect(!parse("\"open", &program), "unterminated string");
  expect(!parse("@", &program), "unexpected character");

  char args[2048];
  int used = snprintf(args, sizeof(args), "fun f() { return g(");
  for (int i = 0; i < 256; i++) {
    used += snprintf(args + used, sizeof(args) - (size_t)used, "%s1",
                     i == 0 ? "" : ",");
  }
  snprintf(args + used, sizeof(args) - (size_t)used, "); }");
  expect(!parse(args, &program), "256 arguments");

  char params[4096];
  used = snprintf(params, sizeof(params), "fun f(");
  for (int i = 0; i < 256; i++) {
    used += snprintf(params + used, sizeof(params) - (size_t)used, "%sp%d",
                     i == 0 ? "" : ",", i);
  }
  snprintf(params + used, sizeof(params) - (size_t)used, ") {}");
  expect(!parse(params, &program), "256 parameters");

  char many[8192];
  used = snprintf(many, sizeof(many), "{");
  for (int i = 0; i < 200; i++) {
    used += snprintf(many + used, sizeof(many) - (size_t)used, "print %d;", i);
  }
  snprintf(many + used, sizeof(many) - (size_t)used, "}");
  expect(parse(many, &program), "arena grows");
  expect(program.statements[0]->as.block.count == 200, "200 prints");
  expect(
      program.arena.chunks != nullptr && program.arena.chunks->next != nullptr,
      "second arena chunk");
  ast_free_program(&program);
  expect(program.arena.chunks == nullptr, "arena released");
  expect(parse("print 1;", &program), "parse after free");
  ast_free_program(&program);

  if (failures != 0) {
    return 1;
  }
  printf("test_parser: ok\n");
  return 0;
}
