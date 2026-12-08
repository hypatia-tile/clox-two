#include "compiler.h"

#include "ast.h"
#include "debug.h"
#include "memory.h"
#include "parser.h"
#include "resolve.h"

// Bytecode emitter: walks a resolved AST and writes a Chunk.
// Local slots match the resolver's numbering (slot 0 = callee / this).

typedef struct {
  bool is_captured;
  int depth;
} EmitLocal;

typedef struct EmitFun {
  struct EmitFun* enclosing;
  EmitLocal locals[UINT8_COUNT];
  int local_count;
  int scope_depth;
  ObjFunction* function;
  Stmt* stmt; // nullptr for the top-level script
} EmitFun;

static EmitFun* current_fun = nullptr;
static bool emit_had_error = false;

static Chunk* current_chunk(void) {
  return &current_fun->function->chunk;
}

static void error_line(int line, const char* message) {
  fprintf(stderr, "[line %d] Error: %s\n", line, message);
  emit_had_error = true;
}

static void emit_byte(uint8_t byte, int line) {
  write_chunk(current_chunk(), byte, line);
}

static void emit_bytes(uint8_t b1, uint8_t b2, int line) {
  emit_byte(b1, line);
  emit_byte(b2, line);
}

static void emit_loop(int loop_start, int line) {
  emit_byte(OP_LOOP, line);
  int offset = current_chunk()->count - loop_start + 2;
  if (offset > UINT16_MAX) {
    error_line(line, "Loop body too large.");
  }
  emit_byte((uint8_t)((offset >> 8) & 0xff), line);
  emit_byte((uint8_t)(offset & 0xff), line);
}

static int emit_jump(uint8_t instruction, int line) {
  emit_byte(instruction, line);
  emit_byte(0xff, line);
  emit_byte(0xff, line);
  return current_chunk()->count - 2;
}

static void patch_jump(int offset) {
  int jump = current_chunk()->count - offset - 2;
  if (jump > UINT16_MAX) {
    error_line(0, "Too much code to jump over.");
  }
  current_chunk()->code[offset] = (uint8_t)((jump >> 8) & 0xff);
  current_chunk()->code[offset + 1] = (uint8_t)(jump & 0xff);
}

static uint8_t make_constant(Value value) {
  int constant = add_constant(current_chunk(), value);
  if (constant > UINT8_MAX) {
    error_line(0, "Too many constants in one chunk.");
    return 0;
  }
  return (uint8_t)constant;
}

static uint8_t identifier_constant(Token* name) {
  return make_constant(OBJ_VAL(copy_string(name->start, name->length)));
}

static void emit_begin_scope(void) {
  current_fun->scope_depth++;
}

static void emit_end_scope(int line) {
  while (current_fun->local_count > 0 &&
         current_fun->locals[current_fun->local_count - 1].depth ==
             current_fun->scope_depth) {
    if (current_fun->locals[current_fun->local_count - 1].is_captured) {
      emit_byte(OP_CLOSE_UPVALUE, line);
    } else {
      emit_byte(OP_POP, line);
    }
    current_fun->local_count--;
  }
  current_fun->scope_depth--;
}

static void emit_add_local(bool is_captured) {
  if (current_fun->local_count >= UINT8_COUNT) {
    error_line(0, "Too many local variables in function.");
    return;
  }
  EmitLocal* local = &current_fun->locals[current_fun->local_count++];
  local->is_captured = is_captured;
  local->depth = current_fun->scope_depth;
}

static void emit_expr(Expr* expr);
static void emit_stmt(Stmt* stmt);
static void emit_function(Stmt* stmt);

static void emit_named_get(ResolveInfo* info, Token* name, int line) {
  switch (info->kind) {
    case RESOLVE_LOCAL:
      emit_bytes(OP_GET_LOCAL, (uint8_t)info->index, line);
      break;
    case RESOLVE_UPVALUE:
      emit_bytes(OP_GET_UPVALUE, (uint8_t)info->index, line);
      break;
    case RESOLVE_GLOBAL:
      emit_bytes(OP_GET_GLOBAL, identifier_constant(name), line);
      break;
    case RESOLVE_NONE:
      error_line(line, "Unresolved variable.");
      break;
  }
}

static void emit_named_set(ResolveInfo* info, Token* name, int line) {
  switch (info->kind) {
    case RESOLVE_LOCAL:
      emit_bytes(OP_SET_LOCAL, (uint8_t)info->index, line);
      break;
    case RESOLVE_UPVALUE:
      emit_bytes(OP_SET_UPVALUE, (uint8_t)info->index, line);
      break;
    case RESOLVE_GLOBAL:
      emit_bytes(OP_SET_GLOBAL, identifier_constant(name), line);
      break;
    case RESOLVE_NONE:
      error_line(line, "Unresolved variable.");
      break;
  }
}

static void emit_expr(Expr* expr) {
  if (expr == nullptr) {
    return;
  }

  switch (expr->type) {
    case EXPR_LITERAL:
      switch (expr->as.literal.kind) {
        case LIT_NIL:
          emit_byte(OP_NIL, expr->line);
          break;
        case LIT_BOOL:
          emit_byte(expr->as.literal.as.boolean ? OP_TRUE : OP_FALSE,
                    expr->line);
          break;
        case LIT_NUMBER:
          emit_bytes(OP_CONSTANT,
                     make_constant(NUMBER_VAL(expr->as.literal.as.number)),
                     expr->line);
          break;
        case LIT_STRING: {
          ObjString* s = copy_string(expr->as.literal.as.string.start,
                                     expr->as.literal.as.string.length);
          emit_bytes(OP_CONSTANT, make_constant(OBJ_VAL(s)), expr->line);
          break;
        }
      }
      break;

    case EXPR_GROUPING:
      emit_expr(expr->as.grouping.expression);
      break;

    case EXPR_UNARY:
      emit_expr(expr->as.unary.right);
      emit_byte(expr->as.unary.op == TOKEN_BANG ? OP_NOT : OP_NEGATE,
                expr->line);
      break;

    case EXPR_BINARY: {
      emit_expr(expr->as.binary.left);
      emit_expr(expr->as.binary.right);
      int line = expr->as.binary.op_line;
      switch (expr->as.binary.op) {
        case TOKEN_BANG_EQUAL:
          emit_bytes(OP_EQUAL, OP_NOT, line);
          break;
        case TOKEN_EQUAL_EQUAL:
          emit_byte(OP_EQUAL, line);
          break;
        case TOKEN_GREATER:
          emit_byte(OP_GREATER, line);
          break;
        case TOKEN_GREATER_EQUAL:
          emit_bytes(OP_LESS, OP_NOT, line);
          break;
        case TOKEN_LESS:
          emit_byte(OP_LESS, line);
          break;
        case TOKEN_LESS_EQUAL:
          emit_bytes(OP_GREATER, OP_NOT, line);
          break;
        case TOKEN_PLUS:
          emit_byte(OP_ADD, line);
          break;
        case TOKEN_MINUS:
          emit_byte(OP_SUBTRACT, line);
          break;
        case TOKEN_STAR:
          emit_byte(OP_MULTIPLY, line);
          break;
        case TOKEN_SLASH:
          emit_byte(OP_DIVIDE, line);
          break;
        default:
          break;
      }
      break;
    }

    case EXPR_LOGICAL:
      if (expr->as.logical.op == TOKEN_AND) {
        emit_expr(expr->as.logical.left);
        int end = emit_jump(OP_JUMP_IF_FALSE, expr->line);
        emit_byte(OP_POP, expr->line);
        emit_expr(expr->as.logical.right);
        patch_jump(end);
      } else {
        emit_expr(expr->as.logical.left);
        int else_jump = emit_jump(OP_JUMP_IF_FALSE, expr->line);
        int end = emit_jump(OP_JUMP, expr->line);
        patch_jump(else_jump);
        emit_byte(OP_POP, expr->line);
        emit_expr(expr->as.logical.right);
        patch_jump(end);
      }
      break;

    case EXPR_VARIABLE:
      emit_named_get(&expr->resolve, &expr->as.variable.name, expr->line);
      break;

    case EXPR_ASSIGN:
      emit_expr(expr->as.assign.value);
      emit_named_set(&expr->resolve, &expr->as.assign.name, expr->line);
      break;

    case EXPR_CALL: {
      // Optimize method calls: obj.method(args) → INVOKE
      if (expr->as.call.callee->type == EXPR_GET) {
        Expr* get = expr->as.call.callee;
        emit_expr(get->as.get.object);
        for (int i = 0; i < expr->as.call.arg_count; i++) {
          emit_expr(expr->as.call.args[i]);
        }
        emit_byte(OP_INVOKE, expr->line);
        emit_byte(identifier_constant(&get->as.get.name), expr->line);
        emit_byte((uint8_t)expr->as.call.arg_count, expr->line);
        break;
      }
      // Optimize super.method(args) → SUPER_INVOKE
      if (expr->as.call.callee->type == EXPR_SUPER) {
        Expr* sup = expr->as.call.callee;
        emit_bytes(OP_GET_LOCAL, 0, expr->line); // this
        Token super_tok = {.type = TOKEN_SUPER,
                           .start = "super",
                           .length = 5,
                           .line = expr->line};
        emit_named_get(&sup->resolve, &super_tok, expr->line);
        for (int i = 0; i < expr->as.call.arg_count; i++) {
          emit_expr(expr->as.call.args[i]);
        }
        emit_byte(OP_SUPER_INVOKE, expr->line);
        emit_byte(identifier_constant(&sup->as.super_.method), expr->line);
        emit_byte((uint8_t)expr->as.call.arg_count, expr->line);
        break;
      }

      emit_expr(expr->as.call.callee);
      for (int i = 0; i < expr->as.call.arg_count; i++) {
        emit_expr(expr->as.call.args[i]);
      }
      emit_bytes(OP_CALL, (uint8_t)expr->as.call.arg_count, expr->line);
      break;
    }

    case EXPR_GET:
      emit_expr(expr->as.get.object);
      emit_bytes(OP_GET_PROPERTY, identifier_constant(&expr->as.get.name),
                 expr->line);
      break;

    case EXPR_SET:
      emit_expr(expr->as.set.object);
      emit_expr(expr->as.set.value);
      emit_bytes(OP_SET_PROPERTY, identifier_constant(&expr->as.set.name),
                 expr->line);
      break;

    case EXPR_THIS:
      emit_named_get(&expr->resolve, &expr->as.this_.keyword, expr->line);
      break;

    case EXPR_SUPER: {
      emit_bytes(OP_GET_LOCAL, 0, expr->line); // this
      Token super_tok = {.type = TOKEN_SUPER,
                         .start = "super",
                         .length = 5,
                         .line = expr->line};
      emit_named_get(&expr->resolve, &super_tok, expr->line);
      emit_bytes(OP_GET_SUPER, identifier_constant(&expr->as.super_.method),
                 expr->line);
      break;
    }
  }
}

static bool is_init_name(Token* name) {
  return name->length == 4 && memcmp(name->start, "init", 4) == 0;
}

static void emit_stmt(Stmt* stmt) {
  if (stmt == nullptr) {
    return;
  }

  switch (stmt->type) {
    case STMT_EXPRESSION:
      emit_expr(stmt->as.expression.expression);
      emit_byte(OP_POP, stmt->line);
      break;

    case STMT_PRINT:
      emit_expr(stmt->as.print.expression);
      emit_byte(OP_PRINT, stmt->line);
      break;

    case STMT_VAR:
      if (stmt->as.var.initializer != nullptr) {
        emit_expr(stmt->as.var.initializer);
      } else {
        emit_byte(OP_NIL, stmt->line);
      }
      if (current_fun->scope_depth == 0) {
        emit_bytes(OP_DEFINE_GLOBAL, identifier_constant(&stmt->as.var.name),
                   stmt->line);
      } else {
        emit_add_local(false);
      }
      break;

    case STMT_BLOCK:
      emit_begin_scope();
      for (int i = 0; i < stmt->as.block.count; i++) {
        emit_stmt(stmt->as.block.statements[i]);
      }
      emit_end_scope(stmt->line);
      break;

    case STMT_IF: {
      emit_expr(stmt->as.if_.condition);
      int then_jump = emit_jump(OP_JUMP_IF_FALSE, stmt->line);
      emit_byte(OP_POP, stmt->line);
      emit_stmt(stmt->as.if_.then_branch);
      int else_jump = emit_jump(OP_JUMP, stmt->line);
      patch_jump(then_jump);
      emit_byte(OP_POP, stmt->line);
      emit_stmt(stmt->as.if_.else_branch);
      patch_jump(else_jump);
      break;
    }

    case STMT_WHILE: {
      int loop_start = current_chunk()->count;
      emit_expr(stmt->as.while_.condition);
      int exit_jump = emit_jump(OP_JUMP_IF_FALSE, stmt->line);
      emit_byte(OP_POP, stmt->line);
      emit_stmt(stmt->as.while_.body);
      emit_loop(loop_start, stmt->line);
      patch_jump(exit_jump);
      emit_byte(OP_POP, stmt->line);
      break;
    }

    case STMT_RETURN:
      if (stmt->as.return_.value != nullptr) {
        emit_expr(stmt->as.return_.value);
      } else if (current_fun->stmt != nullptr &&
                 is_init_name(&current_fun->stmt->as.function.name)) {
        emit_bytes(OP_GET_LOCAL, 0, stmt->line);
      } else {
        emit_byte(OP_NIL, stmt->line);
      }
      emit_byte(OP_RETURN, stmt->line);
      break;

    case STMT_FUNCTION:
      emit_function(stmt);
      if (current_fun->scope_depth == 0) {
        emit_bytes(OP_DEFINE_GLOBAL,
                   identifier_constant(&stmt->as.function.name), stmt->line);
      } else {
        emit_add_local(false);
      }
      break;

    case STMT_CLASS: {
      uint8_t name_constant = identifier_constant(&stmt->as.class_.name);
      emit_bytes(OP_CLASS, name_constant, stmt->line);

      // Remember how the class binding was stored *before* any super scope.
      bool class_is_local = current_fun->scope_depth > 0;
      int class_slot = -1;
      if (class_is_local) {
        emit_add_local(false);
        class_slot = current_fun->local_count - 1;
      } else {
        emit_bytes(OP_DEFINE_GLOBAL, name_constant, stmt->line);
      }

      if (stmt->as.class_.superclass != nullptr) {
        emit_expr(stmt->as.class_.superclass);
        if (class_is_local) {
          emit_bytes(OP_GET_LOCAL, (uint8_t)class_slot, stmt->line);
        } else {
          emit_bytes(OP_GET_GLOBAL, name_constant, stmt->line);
        }
        emit_byte(OP_INHERIT, stmt->line);

        // Synthetic "super" local (captured by methods that use super).
        emit_begin_scope();
        emit_add_local(true);
      }

      // Push class for OP_METHOD (must not use scope_depth here — the super
      // scope would make a global class look local).
      if (class_is_local) {
        emit_bytes(OP_GET_LOCAL, (uint8_t)class_slot, stmt->line);
      } else {
        emit_bytes(OP_GET_GLOBAL, name_constant, stmt->line);
      }

      for (int i = 0; i < stmt->as.class_.method_count; i++) {
        Stmt* method = stmt->as.class_.methods[i];
        emit_function(method);
        emit_bytes(OP_METHOD, identifier_constant(&method->as.function.name),
                   method->line);
      }

      emit_byte(OP_POP, stmt->line); // pop class

      if (stmt->as.class_.superclass != nullptr) {
        emit_end_scope(stmt->line); // pop "super"
      }
      break;
    }
  }
}

static void emit_function(Stmt* stmt) {
  EmitFun fun = {0};
  fun.enclosing = current_fun;
  fun.stmt = stmt;
  fun.function = new_function();
  current_fun = &fun;

  fun.function->arity = stmt->as.function.param_count;
  fun.function->name =
      copy_string(stmt->as.function.name.start, stmt->as.function.name.length);
  fun.function->upvalue_count = stmt->as.function.upvalue_count;

  // Slot 0: reserved for the closure / receiver.
  emit_add_local(false);
  emit_begin_scope();

  for (int i = 0; i < stmt->as.function.param_count; i++) {
    emit_add_local(false);
  }

  for (int i = 0; i < stmt->as.function.body_count; i++) {
    emit_stmt(stmt->as.function.body[i]);
  }

  if (is_init_name(&stmt->as.function.name)) {
    emit_bytes(OP_GET_LOCAL, 0, stmt->line);
  } else {
    emit_byte(OP_NIL, stmt->line);
  }
  emit_byte(OP_RETURN, stmt->line);

#ifdef DEBUG_PRINT_CODE
  if (!emit_had_error) {
    disassemble_chunk(current_chunk(), fun.function->name->chars);
  }
#endif

  ObjFunction* function = fun.function;
  current_fun = fun.enclosing;

  // Emit OP_CLOSURE into the enclosing chunk.
  emit_bytes(OP_CLOSURE, make_constant(OBJ_VAL(function)), stmt->line);
  for (int i = 0; i < stmt->as.function.upvalue_count; i++) {
    emit_byte(stmt->as.function.upvalues[i].is_local ? 1 : 0, stmt->line);
    emit_byte(stmt->as.function.upvalues[i].index, stmt->line);
    if (stmt->as.function.upvalues[i].is_local) {
      uint8_t idx = stmt->as.function.upvalues[i].index;
      if (idx < current_fun->local_count) {
        current_fun->locals[idx].is_captured = true;
      }
    }
  }
}

ObjFunction* compile(const char* source) {
  AstProgram program = {0};
  emit_had_error = false;

  if (!parse(source, &program)) {
    return nullptr;
  }
  if (!resolve(&program)) {
    ast_free_program(&program);
    return nullptr;
  }

  EmitFun script = {0};
  script.function = new_function();
  current_fun = &script;
  emit_add_local(false); // slot 0

  for (int i = 0; i < program.count; i++) {
    emit_stmt(program.statements[i]);
  }

  emit_byte(OP_NIL, 0);
  emit_byte(OP_RETURN, 0);

#ifdef DEBUG_PRINT_CODE
  if (!emit_had_error) {
    disassemble_chunk(current_chunk(), "<script>");
  }
#endif

  ObjFunction* function = script.function;
  current_fun = nullptr;
  ast_free_program(&program);
  return emit_had_error ? nullptr : function;
}

void mark_compiler_roots(void) {
  for (EmitFun* fun = current_fun; fun != nullptr; fun = fun->enclosing) {
    mark_object((Obj*)fun->function);
  }
}
