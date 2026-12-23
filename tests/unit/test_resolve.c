#include <stdio.h>
#include <string.h>

#include "parser.h"
#include "resolve.h"

static int failures = 0;

static void expect(bool cond, const char* label) {
  if (!cond) {
    fprintf(stderr, "FAIL %s\n", label);
    failures++;
  }
}

static bool parse_resolve(const char* source, AstProgram* program) {
  if (!parse(source, program)) {
    return false;
  }
  return resolve(program);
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
  expect(var->resolve.index == 1, "slot");
  ast_free_program(&program);

  expect(parse_resolve("print a;", &program), "resolve global");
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
  Expr* param_use = fun->as.function.body[0]->as.return_.value;
  expect(param_use->resolve.kind == RESOLVE_LOCAL, "param use local");
  expect(param_use->resolve.index == 1, "param use slot");
  ast_free_program(&program);

  expect(parse("{ var a = 1; print a; fun f() { return a; } }", &program),
         "parse capture after use");
  expect(resolve(&program), "resolve capture after use");
  Stmt* captured_block = program.statements[0];
  Stmt* captured_var = captured_block->as.block.statements[0];
  expect(captured_var->type == STMT_VAR, "captured var");
  expect(captured_var->as.var.binding.slot == 1, "captured slot");
  expect(captured_var->as.var.binding.is_captured, "use then capture");
  Stmt* captured_fun = captured_block->as.block.statements[2];
  Expr* upvalue_use = captured_fun->as.function.body[0]->as.return_.value;
  expect(upvalue_use->resolve.kind == RESOLVE_UPVALUE, "upvalue kind");
  expect(upvalue_use->resolve.index == 0, "upvalue index");
  expect(captured_fun->as.function.upvalue_count == 1, "one upvalue");
  expect(captured_fun->as.function.upvalues[0].is_local, "upvalue is local");
  expect(captured_fun->as.function.upvalues[0].index == 1, "upvalue slot");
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

  expect(parse("fun outer() { var a = 1; fun mid() { fun inner() { return a; } "
               "return inner; } return mid; }",
               &program),
         "parse nested capture");
  expect(resolve(&program), "resolve nested capture");
  Stmt* outer = program.statements[0];
  Stmt* mid = outer->as.function.body[1];
  Stmt* inner = mid->as.function.body[0];
  Expr* nested_use = inner->as.function.body[0]->as.return_.value;
  expect(nested_use->resolve.kind == RESOLVE_UPVALUE, "nested upvalue");
  expect(inner->as.function.upvalue_count == 1, "inner one upvalue");
  expect(!inner->as.function.upvalues[0].is_local, "inner captures upvalue");
  expect(mid->as.function.upvalue_count == 1, "mid one upvalue");
  expect(mid->as.function.upvalues[0].is_local, "mid captures local");
  ast_free_program(&program);

  expect(parse("class A { method() { return this; } }", &program),
         "parse this");
  expect(resolve(&program), "resolve this");
  Stmt* method = program.statements[0]->as.class_.methods[0];
  Expr* this_expr = method->as.function.body[0]->as.return_.value;
  expect(this_expr->type == EXPR_THIS, "this expr");
  expect(this_expr->resolve.kind == RESOLVE_LOCAL, "this local");
  expect(this_expr->resolve.index == 0, "this slot");
  ast_free_program(&program);

  expect(parse("class A {} class B < A { method() { return super.method; } }",
               &program),
         "parse super");
  expect(resolve(&program), "resolve super");
  Stmt* subclass = program.statements[1];
  expect(subclass->as.class_.super_binding.is_captured, "super captured");
  Expr* super_expr =
      subclass->as.class_.methods[0]->as.function.body[0]->as.return_.value;
  expect(super_expr->type == EXPR_SUPER, "super expr");
  expect(super_expr->resolve.kind == RESOLVE_UPVALUE, "super upvalue");
  ast_free_program(&program);

  expect(parse("class A {} class B < A {}", &program), "parse unused super");
  expect(resolve(&program), "resolve unused super");
  expect(program.statements[1]->as.class_.super_binding.is_captured,
         "unused super captured");
  ast_free_program(&program);

  expect(parse("{ var a = a; }", &program), "parse self init");
  expect(!resolve(&program), "self init rejected");
  ast_free_program(&program);

  expect(parse("{ var a = 1; var a = 2; }", &program), "parse duplicate");
  expect(!resolve(&program), "duplicate rejected");
  ast_free_program(&program);

  expect(parse("return 1;", &program), "parse top return");
  expect(!resolve(&program), "top return rejected");
  ast_free_program(&program);

  expect(parse("class A { init() { return 1; } }", &program),
         "parse init return");
  expect(!resolve(&program), "init value return rejected");
  ast_free_program(&program);

  expect(parse("class A { init() { return; } }", &program),
         "parse bare init return");
  expect(resolve(&program), "bare init return allowed");
  ast_free_program(&program);

  expect(parse("fun f() { return this; }", &program), "parse this outside");
  expect(!resolve(&program), "this outside rejected");
  ast_free_program(&program);

  expect(parse("fun f() { return super.m; }", &program), "parse super outside");
  expect(!resolve(&program), "super outside rejected");
  ast_free_program(&program);

  expect(parse("class A { m() { return super.m; } }", &program),
         "parse super without parent");
  expect(!resolve(&program), "super without parent rejected");
  ast_free_program(&program);

  expect(parse("class A < A {}", &program), "parse self inherit");
  expect(!resolve(&program), "self inherit rejected");
  ast_free_program(&program);

  char locals[8192];
  int used = snprintf(locals, sizeof(locals), "fun f() {");
  for (int i = 0; i < 256; i++) {
    used +=
        snprintf(locals + used, sizeof(locals) - (size_t)used, "var v%d;", i);
  }
  snprintf(locals + used, sizeof(locals) - (size_t)used, "}");
  expect(parse(locals, &program), "parse 256th local");
  expect(!resolve(&program), "257th local rejected");
  ast_free_program(&program);

  if (failures != 0) {
    return 1;
  }
  printf("test_resolve: ok\n");
  return 0;
}
