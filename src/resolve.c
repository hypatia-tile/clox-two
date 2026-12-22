#include "resolve.h"

#include "common.h"

// Scope analysis inspired by the book's jlox Resolver, adapted for bytecode
// slots and upvalues. See:
// https://craftinginterpreters.com/resolving-and-binding.html
// https://craftinginterpreters.com/closures.html

// Lookup miss inside one resolve walk. Not an AST sentinel.
enum { RESOLVE_NOT_FOUND = -1 };

typedef enum {
  FUNCTION_NONE,
  FUNCTION_FUNCTION,
  FUNCTION_INITIALIZER,
  FUNCTION_METHOD,
} FunctionType;

typedef enum {
  CLASS_NONE,
  CLASS_CLASS,
  CLASS_SUBCLASS,
} ClassType;

typedef struct {
  Token name;
  int depth;
  bool is_captured;
  bool defined;
  LocalBinding* binding; // AST annotation updated when this local is captured
} Local;

typedef struct {
  uint8_t index;
  bool is_local;
} Upvalue;

typedef struct CompilerScope {
  struct CompilerScope* enclosing;
  Local locals[UINT8_COUNT];
  int local_count;
  Upvalue upvalues[UINT8_COUNT];
  int upvalue_count;
  int scope_depth;
  FunctionType function_type;
} CompilerScope;

typedef struct {
  CompilerScope* current;
  ClassType current_class;
  bool had_error;
} Resolver;

static void resolve_stmt(Resolver* r, Stmt* stmt);
static void resolve_expr(Resolver* r, Expr* expr);
static void resolve_function(Resolver* r, Stmt* stmt, FunctionType type);

static void error_token(Resolver* r, Token* name, const char* message) {
  fprintf(stderr, "[line %d] Error at '%.*s': %s\n", name->line, name->length,
          name->start, message);
  r->had_error = true;
}

static void init_scope(CompilerScope* scope, CompilerScope* enclosing,
                       FunctionType type) {
  scope->enclosing = enclosing;
  scope->local_count = 0;
  scope->upvalue_count = 0;
  scope->scope_depth = 0;
  scope->function_type = type;

  // Slot 0 is reserved for the callee / receiver (book convention).
  Local* local = &scope->locals[scope->local_count++];
  local->depth = 0;
  local->is_captured = false;
  local->defined = true;
  local->binding = nullptr;
  if (type != FUNCTION_FUNCTION && type != FUNCTION_NONE) {
    local->name.start = "this";
    local->name.length = 4;
  } else {
    local->name.start = "";
    local->name.length = 0;
  }
}

static void begin_scope(Resolver* r) {
  r->current->scope_depth++;
}

static void end_scope(Resolver* r) {
  CompilerScope* scope = r->current;
  while (scope->local_count > 0 &&
         scope->locals[scope->local_count - 1].depth == scope->scope_depth) {
    scope->local_count--;
  }
  scope->scope_depth--;
}

static bool identifiers_equal(Token* a, Token* b) {
  if (a->length != b->length) {
    return false;
  }
  return memcmp(a->start, b->start, (size_t)a->length) == 0;
}

static void add_local(Resolver* r, Token name) {
  CompilerScope* scope = r->current;
  if (scope->local_count == UINT8_COUNT) {
    error_token(r, &name, "Too many local variables in function.");
    return;
  }

  Local* local = &scope->locals[scope->local_count++];
  local->name = name;
  local->depth = -1; // declared but not yet defined
  local->is_captured = false;
  local->defined = false;
  local->binding = nullptr;
}

static void bind_local(Resolver* r, LocalBinding* binding) {
  CompilerScope* scope = r->current;
  if (scope->scope_depth == 0 || scope->local_count == 0) {
    return;
  }

  Local* local = &scope->locals[scope->local_count - 1];
  binding->slot = scope->local_count - 1;
  binding->is_captured = local->is_captured;
  local->binding = binding;
}

static void mark_captured(Local* local) {
  local->is_captured = true;
  if (local->binding != nullptr) {
    local->binding->is_captured = true;
  }
}

static void declare_variable(Resolver* r, Token* name) {
  if (r->current->scope_depth == 0) {
    return; // global
  }

  CompilerScope* scope = r->current;
  for (int i = scope->local_count - 1; i >= 0; i--) {
    Local* local = &scope->locals[i];
    if (local->depth != -1 && local->depth < scope->scope_depth) {
      break;
    }
    if (identifiers_equal(name, &local->name)) {
      error_token(r, name, "Already a variable with this name in this scope.");
    }
  }

  add_local(r, *name);
}

static void define_variable(Resolver* r, Token* name) {
  (void)name;
  if (r->current->scope_depth == 0) {
    return;
  }
  r->current->locals[r->current->local_count - 1].depth =
      r->current->scope_depth;
  r->current->locals[r->current->local_count - 1].defined = true;
}

static int add_upvalue(Resolver* r, CompilerScope* scope, uint8_t index,
                       bool is_local, Token* name) {
  for (int i = 0; i < scope->upvalue_count; i++) {
    Upvalue* upvalue = &scope->upvalues[i];
    if (upvalue->index == index && upvalue->is_local == is_local) {
      return i;
    }
  }

  if (scope->upvalue_count == UINT8_COUNT) {
    error_token(r, name, "Too many closure variables in function.");
    return 0;
  }

  scope->upvalues[scope->upvalue_count].is_local = is_local;
  scope->upvalues[scope->upvalue_count].index = index;
  return scope->upvalue_count++;
}

static int resolve_local(Resolver* r, CompilerScope* scope, Token* name,
                         bool for_write) {
  (void)for_write;
  for (int i = scope->local_count - 1; i >= 0; i--) {
    Local* local = &scope->locals[i];
    if (identifiers_equal(name, &local->name)) {
      if (local->depth == -1) {
        error_token(r, name,
                    "Can't read local variable in its own initializer.");
      }
      return i;
    }
  }
  return RESOLVE_NOT_FOUND;
}

static int resolve_upvalue(Resolver* r, CompilerScope* scope, Token* name) {
  if (scope->enclosing == nullptr) {
    return RESOLVE_NOT_FOUND;
  }

  int local = resolve_local(r, scope->enclosing, name, false);
  if (local != RESOLVE_NOT_FOUND) {
    mark_captured(&scope->enclosing->locals[local]);
    return add_upvalue(r, scope, (uint8_t)local, true, name);
  }

  int upvalue = resolve_upvalue(r, scope->enclosing, name);
  if (upvalue != RESOLVE_NOT_FOUND) {
    return add_upvalue(r, scope, (uint8_t)upvalue, false, name);
  }

  return RESOLVE_NOT_FOUND;
}

static void resolve_name(Resolver* r, Expr* expr, Token* name, bool for_write) {
  (void)for_write;
  int local = resolve_local(r, r->current, name, for_write);
  if (local != RESOLVE_NOT_FOUND) {
    expr->resolve.kind = RESOLVE_LOCAL;
    expr->resolve.index = local;
    return;
  }

  int upvalue = resolve_upvalue(r, r->current, name);
  if (upvalue != RESOLVE_NOT_FOUND) {
    expr->resolve.kind = RESOLVE_UPVALUE;
    expr->resolve.index = upvalue;
    return;
  }

  expr->resolve.kind = RESOLVE_GLOBAL;
  expr->resolve.index = RESOLVE_INDEX_NONE;
}

static void resolve_block(Resolver* r, Stmt** statements, int count) {
  for (int i = 0; i < count; i++) {
    resolve_stmt(r, statements[i]);
  }
}

static void resolve_function(Resolver* r, Stmt* stmt, FunctionType type) {
  CompilerScope scope;
  init_scope(&scope, r->current, type);
  r->current = &scope;
  stmt->as.function.callee.slot = 0;
  stmt->as.function.callee.is_captured = false;
  scope.locals[0].binding = &stmt->as.function.callee;
  begin_scope(r);

  for (int i = 0; i < stmt->as.function.param_count; i++) {
    declare_variable(r, &stmt->as.function.params[i]);
    define_variable(r, &stmt->as.function.params[i]);
    bind_local(r, &stmt->as.function.param_bindings[i]);
  }

  resolve_block(r, stmt->as.function.body, stmt->as.function.body_count);

  r->current = scope.enclosing;

  stmt->as.function.callee.is_captured = scope.locals[0].is_captured;
  stmt->as.function.upvalue_count = scope.upvalue_count;
  for (int i = 0; i < scope.upvalue_count; i++) {
    stmt->as.function.upvalues[i].index = scope.upvalues[i].index;
    stmt->as.function.upvalues[i].is_local = scope.upvalues[i].is_local;
  }
}

static void resolve_expr(Resolver* r, Expr* expr) {
  if (expr == nullptr) {
    return;
  }

  switch (expr->type) {
    case EXPR_ASSIGN:
      resolve_expr(r, expr->as.assign.value);
      resolve_name(r, expr, &expr->as.assign.name, true);
      break;
    case EXPR_BINARY:
      resolve_expr(r, expr->as.binary.left);
      resolve_expr(r, expr->as.binary.right);
      break;
    case EXPR_CALL:
      resolve_expr(r, expr->as.call.callee);
      for (int i = 0; i < expr->as.call.arg_count; i++) {
        resolve_expr(r, expr->as.call.args[i]);
      }
      break;
    case EXPR_GET:
      resolve_expr(r, expr->as.get.object);
      break;
    case EXPR_GROUPING:
      resolve_expr(r, expr->as.grouping.expression);
      break;
    case EXPR_LITERAL:
      break;
    case EXPR_LOGICAL:
      resolve_expr(r, expr->as.logical.left);
      resolve_expr(r, expr->as.logical.right);
      break;
    case EXPR_SET:
      resolve_expr(r, expr->as.set.value);
      resolve_expr(r, expr->as.set.object);
      break;
    case EXPR_SUPER: {
      if (r->current_class == CLASS_NONE) {
        error_token(r, &expr->as.super_.keyword,
                    "Can't use 'super' outside of a class.");
      } else if (r->current_class != CLASS_SUBCLASS) {
        error_token(r, &expr->as.super_.keyword,
                    "Can't use 'super' in a class with no superclass.");
      }
      Token super_name = {.start = "super",
                          .length = 5,
                          .line = expr->line,
                          .type = TOKEN_SUPER};
      resolve_name(r, expr, &super_name, false);
      break;
    }
    case EXPR_THIS:
      if (r->current_class == CLASS_NONE) {
        error_token(r, &expr->as.this_.keyword,
                    "Can't use 'this' outside of a class.");
        break;
      }
      resolve_name(r, expr, &expr->as.this_.keyword, false);
      break;
    case EXPR_UNARY:
      resolve_expr(r, expr->as.unary.right);
      break;
    case EXPR_VARIABLE:
      resolve_name(r, expr, &expr->as.variable.name, false);
      break;
  }
}

static void resolve_stmt(Resolver* r, Stmt* stmt) {
  if (stmt == nullptr) {
    return;
  }

  switch (stmt->type) {
    case STMT_BLOCK:
      begin_scope(r);
      resolve_block(r, stmt->as.block.statements, stmt->as.block.count);
      end_scope(r);
      break;
    case STMT_CLASS: {
      // Methods get `this` as their own slot 0 (see init_scope). A surrounding
      // "super" local is only introduced when the class has a superclass, so
      // methods can capture it as an upvalue — same layout as the book’s clox.
      ClassType enclosing_class = r->current_class;
      r->current_class = CLASS_CLASS;

      declare_variable(r, &stmt->as.class_.name);
      define_variable(r, &stmt->as.class_.name);
      bind_local(r, &stmt->as.class_.binding);

      if (stmt->as.class_.superclass != nullptr) {
        r->current_class = CLASS_SUBCLASS;
        if (identifiers_equal(&stmt->as.class_.name,
                              &stmt->as.class_.superclass->as.variable.name)) {
          error_token(r, &stmt->as.class_.superclass->as.variable.name,
                      "A class can't inherit from itself.");
        }
        resolve_expr(r, stmt->as.class_.superclass);

        begin_scope(r);
        Token super_token = {.start = "super",
                             .length = 5,
                             .line = stmt->line,
                             .type = TOKEN_SUPER};
        add_local(r, super_token);
        define_variable(r, &super_token);
        bind_local(r, &stmt->as.class_.super_binding);
        // Methods close over super; keep the slot captured so emit still
        // closes it even when no method mentions super.
        mark_captured(&r->current->locals[r->current->local_count - 1]);
      }

      for (int i = 0; i < stmt->as.class_.method_count; i++) {
        FunctionType declaration = FUNCTION_METHOD;
        Stmt* method = stmt->as.class_.methods[i];
        if (method->as.function.name.length == 4 &&
            memcmp(method->as.function.name.start, "init", 4) == 0) {
          declaration = FUNCTION_INITIALIZER;
        }
        resolve_function(r, method, declaration);
      }

      if (stmt->as.class_.superclass != nullptr) {
        end_scope(r);
      }

      r->current_class = enclosing_class;
      break;
    }
    case STMT_EXPRESSION:
      resolve_expr(r, stmt->as.expression.expression);
      break;
    case STMT_FUNCTION:
      declare_variable(r, &stmt->as.function.name);
      define_variable(r, &stmt->as.function.name);
      bind_local(r, &stmt->as.function.binding);
      resolve_function(r, stmt, FUNCTION_FUNCTION);
      break;
    case STMT_IF:
      resolve_expr(r, stmt->as.if_.condition);
      resolve_stmt(r, stmt->as.if_.then_branch);
      resolve_stmt(r, stmt->as.if_.else_branch);
      break;
    case STMT_PRINT:
      resolve_expr(r, stmt->as.print.expression);
      break;
    case STMT_RETURN:
      if (r->current->function_type == FUNCTION_NONE) {
        error_token(r, &stmt->as.return_.keyword,
                    "Can't return from top-level code.");
      }
      if (stmt->as.return_.value != nullptr) {
        if (r->current->function_type == FUNCTION_INITIALIZER) {
          error_token(r, &stmt->as.return_.keyword,
                      "Can't return a value from an initializer.");
        }
        resolve_expr(r, stmt->as.return_.value);
      }
      break;
    case STMT_VAR:
      declare_variable(r, &stmt->as.var.name);
      bind_local(r, &stmt->as.var.binding);
      if (stmt->as.var.initializer != nullptr) {
        resolve_expr(r, stmt->as.var.initializer);
      }
      define_variable(r, &stmt->as.var.name);
      break;
    case STMT_WHILE:
      resolve_expr(r, stmt->as.while_.condition);
      resolve_stmt(r, stmt->as.while_.body);
      break;
  }
}

bool resolve(AstProgram* program) {
  CompilerScope top;
  init_scope(&top, nullptr, FUNCTION_NONE);

  Resolver resolver = {
      .current = &top,
      .current_class = CLASS_NONE,
      .had_error = false,
  };

  resolve_block(&resolver, program->statements, program->count);
  return !resolver.had_error;
}
