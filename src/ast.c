#include "ast.h"

#include "ast_alloc.h"

Expr* ast_new_expr(ExprType type, int line) {
  Expr* expr = AST_ALLOCATE(Expr, 1);
  memset(expr, 0, sizeof(Expr));
  expr->type = type;
  expr->line = line;
  expr->resolve.kind = RESOLVE_NONE;
  expr->resolve.index = RESOLVE_INDEX_NONE;
  return expr;
}

Stmt* ast_new_stmt(StmtType type, int line) {
  Stmt* stmt = AST_ALLOCATE(Stmt, 1);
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

void ast_free_expr(Expr* expr) {
  if (expr == nullptr) {
    return;
  }

  switch (expr->type) {
    case EXPR_BINARY:
      ast_free_expr(expr->as.binary.left);
      ast_free_expr(expr->as.binary.right);
      break;
    case EXPR_CALL:
      ast_free_expr(expr->as.call.callee);
      for (int i = 0; i < expr->as.call.arg_count; i++) {
        ast_free_expr(expr->as.call.args[i]);
      }
      AST_FREE_ARRAY(Expr*, expr->as.call.args, expr->as.call.arg_count);
      break;
    case EXPR_GET:
      ast_free_expr(expr->as.get.object);
      break;
    case EXPR_GROUPING:
      ast_free_expr(expr->as.grouping.expression);
      break;
    case EXPR_LITERAL:
      break;
    case EXPR_LOGICAL:
      ast_free_expr(expr->as.logical.left);
      ast_free_expr(expr->as.logical.right);
      break;
    case EXPR_SET:
      ast_free_expr(expr->as.set.object);
      ast_free_expr(expr->as.set.value);
      break;
    case EXPR_SUPER:
    case EXPR_THIS:
    case EXPR_VARIABLE:
      break;
    case EXPR_UNARY:
      ast_free_expr(expr->as.unary.right);
      break;
    case EXPR_ASSIGN:
      ast_free_expr(expr->as.assign.value);
      break;
  }

  AST_FREE(Expr, expr);
}

void ast_free_stmt(Stmt* stmt) {
  if (stmt == nullptr) {
    return;
  }

  switch (stmt->type) {
    case STMT_BLOCK:
      for (int i = 0; i < stmt->as.block.count; i++) {
        ast_free_stmt(stmt->as.block.statements[i]);
      }
      AST_FREE_ARRAY(Stmt*, stmt->as.block.statements, stmt->as.block.count);
      break;
    case STMT_CLASS:
      ast_free_expr(stmt->as.class_.superclass);
      for (int i = 0; i < stmt->as.class_.method_count; i++) {
        ast_free_stmt(stmt->as.class_.methods[i]);
      }
      AST_FREE_ARRAY(Stmt*, stmt->as.class_.methods,
                     stmt->as.class_.method_count);
      break;
    case STMT_EXPRESSION:
      ast_free_expr(stmt->as.expression.expression);
      break;
    case STMT_FUNCTION:
      AST_FREE_ARRAY(Token, stmt->as.function.params,
                     stmt->as.function.param_count);
      for (int i = 0; i < stmt->as.function.body_count; i++) {
        ast_free_stmt(stmt->as.function.body[i]);
      }
      AST_FREE_ARRAY(Stmt*, stmt->as.function.body,
                     stmt->as.function.body_count);
      break;
    case STMT_IF:
      ast_free_expr(stmt->as.if_.condition);
      ast_free_stmt(stmt->as.if_.then_branch);
      ast_free_stmt(stmt->as.if_.else_branch);
      break;
    case STMT_PRINT:
      ast_free_expr(stmt->as.print.expression);
      break;
    case STMT_RETURN:
      ast_free_expr(stmt->as.return_.value);
      break;
    case STMT_VAR:
      ast_free_expr(stmt->as.var.initializer);
      break;
    case STMT_WHILE:
      ast_free_expr(stmt->as.while_.condition);
      ast_free_stmt(stmt->as.while_.body);
      break;
  }

  AST_FREE(Stmt, stmt);
}

void ast_free_program(AstProgram* program) {
  if (program == nullptr) {
    return;
  }
  for (int i = 0; i < program->count; i++) {
    ast_free_stmt(program->statements[i]);
  }
  AST_FREE_ARRAY(Stmt*, program->statements, program->capacity);
  program->statements = nullptr;
  program->count = 0;
  program->capacity = 0;
}
