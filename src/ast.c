#include "ast.h"

Expr* ast_new_expr(Arena* arena, ExprType type, int line) {
  Expr* expr = AST_ALLOCATE(arena, Expr, 1);
  memset(expr, 0, sizeof(Expr));
  expr->type = type;
  expr->line = line;
  expr->resolve.kind = RESOLVE_NONE;
  expr->resolve.index = RESOLVE_INDEX_NONE;
  return expr;
}

Stmt* ast_new_stmt(Arena* arena, StmtType type, int line) {
  Stmt* stmt = AST_ALLOCATE(arena, Stmt, 1);
  memset(stmt, 0, sizeof(Stmt));
  stmt->type = type;
  stmt->line = line;
  switch (type) {
    case STMT_CLASS:
      stmt->as.class_.binding.slot = LOCAL_SLOT_NONE;
      stmt->as.class_.super_binding.slot = LOCAL_SLOT_NONE;
      break;
    case STMT_FUNCTION:
      stmt->as.function.binding.slot = LOCAL_SLOT_NONE;
      stmt->as.function.callee.slot = LOCAL_SLOT_NONE;
      for (int i = 0; i < UINT8_COUNT; i++) {
        stmt->as.function.param_bindings[i].slot = LOCAL_SLOT_NONE;
      }
      break;
    case STMT_VAR:
      stmt->as.var.binding.slot = LOCAL_SLOT_NONE;
      break;
    default:
      break;
  }
  return stmt;
}

void ast_free_program(AstProgram* program) {
  if (program == nullptr) {
    return;
  }
  arena_destroy(&program->arena);
  program->statements = nullptr;
  program->count = 0;
  program->capacity = 0;
}
