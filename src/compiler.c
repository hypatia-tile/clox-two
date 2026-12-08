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

static bool emit_had_error = false;

static EmitFun* current(VM* vm) {
  return (EmitFun*)vm->compiler;
}

static Chunk* current_chunk(VM* vm) {
  return &current(vm)->function->chunk;
}

static void error_line(int line, const char* message) {
  fprintf(stderr, "[line %d] Error: %s\n", line, message);
  emit_had_error = true;
}

static void emit_byte(VM* vm, uint8_t byte, int line) {
  write_chunk(vm, current_chunk(vm), byte, line);
}

static void emit_bytes(VM* vm, uint8_t b1, uint8_t b2, int line) {
  emit_byte(vm, b1, line);
  emit_byte(vm, b2, line);
}

static void emit_loop(VM* vm, int loop_start, int line) {
  emit_byte(vm, OP_LOOP, line);
  int offset = current_chunk(vm)->count - loop_start + 2;
  if (offset > UINT16_MAX) {
    error_line(line, "Loop body too large.");
  }
  emit_byte(vm, (uint8_t)((offset >> 8) & 0xff), line);
  emit_byte(vm, (uint8_t)(offset & 0xff), line);
}

static int emit_jump(VM* vm, uint8_t instruction, int line) {
  emit_byte(vm, instruction, line);
  emit_byte(vm, 0xff, line);
  emit_byte(vm, 0xff, line);
  return current_chunk(vm)->count - 2;
}

static void patch_jump(VM* vm, int offset) {
  int jump = current_chunk(vm)->count - offset - 2;
  if (jump > UINT16_MAX) {
    error_line(0, "Too much code to jump over.");
  }
  current_chunk(vm)->code[offset] = (uint8_t)((jump >> 8) & 0xff);
  current_chunk(vm)->code[offset + 1] = (uint8_t)(jump & 0xff);
}

static uint8_t make_constant(VM* vm, Value value) {
  int constant = add_constant(vm, current_chunk(vm), value);
  if (constant > UINT8_MAX) {
    error_line(0, "Too many constants in one chunk.");
    return 0;
  }
  return (uint8_t)constant;
}

static uint8_t identifier_constant(VM* vm, Token* name) {
  return make_constant(vm, OBJ_VAL(copy_string(vm, name->start, name->length)));
}

static void emit_begin_scope(VM* vm) {
  current(vm)->scope_depth++;
}

static void emit_end_scope(VM* vm, int line) {
  EmitFun* fun = current(vm);
  while (fun->local_count > 0 &&
         fun->locals[fun->local_count - 1].depth == fun->scope_depth) {
    if (fun->locals[fun->local_count - 1].is_captured) {
      emit_byte(vm, OP_CLOSE_UPVALUE, line);
    } else {
      emit_byte(vm, OP_POP, line);
    }
    fun->local_count--;
  }
  fun->scope_depth--;
}

static void emit_add_local(VM* vm, bool is_captured) {
  EmitFun* fun = current(vm);
  if (fun->local_count >= UINT8_COUNT) {
    error_line(0, "Too many local variables in function.");
    return;
  }
  EmitLocal* local = &fun->locals[fun->local_count++];
  local->is_captured = is_captured;
  local->depth = fun->scope_depth;
}

static void emit_expr(VM* vm, Expr* expr);
static void emit_stmt(VM* vm, Stmt* stmt);
static void emit_function(VM* vm, Stmt* stmt);

static void emit_named_get(VM* vm, ResolveInfo* info, Token* name, int line) {
  switch (info->kind) {
    case RESOLVE_LOCAL:
      emit_bytes(vm, OP_GET_LOCAL, (uint8_t)info->index, line);
      break;
    case RESOLVE_UPVALUE:
      emit_bytes(vm, OP_GET_UPVALUE, (uint8_t)info->index, line);
      break;
    case RESOLVE_GLOBAL:
      emit_bytes(vm, OP_GET_GLOBAL, identifier_constant(vm, name), line);
      break;
    case RESOLVE_NONE:
      error_line(line, "Unresolved variable.");
      break;
  }
}

static void emit_named_set(VM* vm, ResolveInfo* info, Token* name, int line) {
  switch (info->kind) {
    case RESOLVE_LOCAL:
      emit_bytes(vm, OP_SET_LOCAL, (uint8_t)info->index, line);
      break;
    case RESOLVE_UPVALUE:
      emit_bytes(vm, OP_SET_UPVALUE, (uint8_t)info->index, line);
      break;
    case RESOLVE_GLOBAL:
      emit_bytes(vm, OP_SET_GLOBAL, identifier_constant(vm, name), line);
      break;
    case RESOLVE_NONE:
      error_line(line, "Unresolved variable.");
      break;
  }
}

static void emit_expr(VM* vm, Expr* expr) {
  if (expr == nullptr) {
    return;
  }

  switch (expr->type) {
    case EXPR_LITERAL:
      switch (expr->as.literal.kind) {
        case LIT_NIL:
          emit_byte(vm, OP_NIL, expr->line);
          break;
        case LIT_BOOL:
          emit_byte(vm, expr->as.literal.as.boolean ? OP_TRUE : OP_FALSE,
                    expr->line);
          break;
        case LIT_NUMBER:
          emit_bytes(vm, OP_CONSTANT,
                     make_constant(vm, NUMBER_VAL(expr->as.literal.as.number)),
                     expr->line);
          break;
        case LIT_STRING: {
          ObjString* s =
              copy_string(vm, expr->as.literal.as.string.start,
                          expr->as.literal.as.string.length);
          emit_bytes(vm, OP_CONSTANT, make_constant(vm, OBJ_VAL(s)),
                     expr->line);
          break;
        }
      }
      break;

    case EXPR_GROUPING:
      emit_expr(vm, expr->as.grouping.expression);
      break;

    case EXPR_UNARY:
      emit_expr(vm, expr->as.unary.right);
      emit_byte(vm, expr->as.unary.op == TOKEN_BANG ? OP_NOT : OP_NEGATE,
                expr->line);
      break;

    case EXPR_BINARY: {
      emit_expr(vm, expr->as.binary.left);
      emit_expr(vm, expr->as.binary.right);
      int line = expr->as.binary.op_line;
      switch (expr->as.binary.op) {
        case TOKEN_BANG_EQUAL:
          emit_bytes(vm, OP_EQUAL, OP_NOT, line);
          break;
        case TOKEN_EQUAL_EQUAL:
          emit_byte(vm, OP_EQUAL, line);
          break;
        case TOKEN_GREATER:
          emit_byte(vm, OP_GREATER, line);
          break;
        case TOKEN_GREATER_EQUAL:
          emit_bytes(vm, OP_LESS, OP_NOT, line);
          break;
        case TOKEN_LESS:
          emit_byte(vm, OP_LESS, line);
          break;
        case TOKEN_LESS_EQUAL:
          emit_bytes(vm, OP_GREATER, OP_NOT, line);
          break;
        case TOKEN_PLUS:
          emit_byte(vm, OP_ADD, line);
          break;
        case TOKEN_MINUS:
          emit_byte(vm, OP_SUBTRACT, line);
          break;
        case TOKEN_STAR:
          emit_byte(vm, OP_MULTIPLY, line);
          break;
        case TOKEN_SLASH:
          emit_byte(vm, OP_DIVIDE, line);
          break;
        default:
          break;
      }
      break;
    }

    case EXPR_LOGICAL:
      if (expr->as.logical.op == TOKEN_AND) {
        emit_expr(vm, expr->as.logical.left);
        int end = emit_jump(vm, OP_JUMP_IF_FALSE, expr->line);
        emit_byte(vm, OP_POP, expr->line);
        emit_expr(vm, expr->as.logical.right);
        patch_jump(vm, end);
      } else {
        emit_expr(vm, expr->as.logical.left);
        int else_jump = emit_jump(vm, OP_JUMP_IF_FALSE, expr->line);
        int end = emit_jump(vm, OP_JUMP, expr->line);
        patch_jump(vm, else_jump);
        emit_byte(vm, OP_POP, expr->line);
        emit_expr(vm, expr->as.logical.right);
        patch_jump(vm, end);
      }
      break;

    case EXPR_VARIABLE:
      emit_named_get(vm, &expr->resolve, &expr->as.variable.name, expr->line);
      break;

    case EXPR_ASSIGN:
      emit_expr(vm, expr->as.assign.value);
      emit_named_set(vm, &expr->resolve, &expr->as.assign.name, expr->line);
      break;

    case EXPR_CALL: {
      // Optimize method calls: obj.method(args) → INVOKE
      if (expr->as.call.callee->type == EXPR_GET) {
        Expr* get = expr->as.call.callee;
        emit_expr(vm, get->as.get.object);
        for (int i = 0; i < expr->as.call.arg_count; i++) {
          emit_expr(vm, expr->as.call.args[i]);
        }
        emit_byte(vm, OP_INVOKE, expr->line);
        emit_byte(vm, identifier_constant(vm, &get->as.get.name), expr->line);
        emit_byte(vm, (uint8_t)expr->as.call.arg_count, expr->line);
        break;
      }
      // Optimize super.method(args) → SUPER_INVOKE
      if (expr->as.call.callee->type == EXPR_SUPER) {
        Expr* sup = expr->as.call.callee;
        emit_bytes(vm, OP_GET_LOCAL, 0, expr->line); // this
        Token super_tok = {.type = TOKEN_SUPER,
                           .start = "super",
                           .length = 5,
                           .line = expr->line};
        emit_named_get(vm, &sup->resolve, &super_tok, expr->line);
        for (int i = 0; i < expr->as.call.arg_count; i++) {
          emit_expr(vm, expr->as.call.args[i]);
        }
        emit_byte(vm, OP_SUPER_INVOKE, expr->line);
        emit_byte(vm, identifier_constant(vm, &sup->as.super_.method),
                  expr->line);
        emit_byte(vm, (uint8_t)expr->as.call.arg_count, expr->line);
        break;
      }

      emit_expr(vm, expr->as.call.callee);
      for (int i = 0; i < expr->as.call.arg_count; i++) {
        emit_expr(vm, expr->as.call.args[i]);
      }
      emit_bytes(vm, OP_CALL, (uint8_t)expr->as.call.arg_count, expr->line);
      break;
    }

    case EXPR_GET:
      emit_expr(vm, expr->as.get.object);
      emit_bytes(vm, OP_GET_PROPERTY,
                 identifier_constant(vm, &expr->as.get.name), expr->line);
      break;

    case EXPR_SET:
      emit_expr(vm, expr->as.set.object);
      emit_expr(vm, expr->as.set.value);
      emit_bytes(vm, OP_SET_PROPERTY,
                 identifier_constant(vm, &expr->as.set.name), expr->line);
      break;

    case EXPR_THIS:
      emit_named_get(vm, &expr->resolve, &expr->as.this_.keyword, expr->line);
      break;

    case EXPR_SUPER: {
      emit_bytes(vm, OP_GET_LOCAL, 0, expr->line); // this
      Token super_tok = {.type = TOKEN_SUPER,
                         .start = "super",
                         .length = 5,
                         .line = expr->line};
      emit_named_get(vm, &expr->resolve, &super_tok, expr->line);
      emit_bytes(vm, OP_GET_SUPER,
                 identifier_constant(vm, &expr->as.super_.method), expr->line);
      break;
    }
  }
}

static bool is_init_name(Token* name) {
  return name->length == 4 && memcmp(name->start, "init", 4) == 0;
}

static void emit_stmt(VM* vm, Stmt* stmt) {
  if (stmt == nullptr) {
    return;
  }

  EmitFun* fun = current(vm);

  switch (stmt->type) {
    case STMT_EXPRESSION:
      emit_expr(vm, stmt->as.expression.expression);
      emit_byte(vm, OP_POP, stmt->line);
      break;

    case STMT_PRINT:
      emit_expr(vm, stmt->as.print.expression);
      emit_byte(vm, OP_PRINT, stmt->line);
      break;

    case STMT_VAR:
      if (stmt->as.var.initializer != nullptr) {
        emit_expr(vm, stmt->as.var.initializer);
      } else {
        emit_byte(vm, OP_NIL, stmt->line);
      }
      if (fun->scope_depth == 0) {
        emit_bytes(vm, OP_DEFINE_GLOBAL,
                   identifier_constant(vm, &stmt->as.var.name), stmt->line);
      } else {
        emit_add_local(vm, false);
      }
      break;

    case STMT_BLOCK:
      emit_begin_scope(vm);
      for (int i = 0; i < stmt->as.block.count; i++) {
        emit_stmt(vm, stmt->as.block.statements[i]);
      }
      emit_end_scope(vm, stmt->line);
      break;

    case STMT_IF: {
      emit_expr(vm, stmt->as.if_.condition);
      int then_jump = emit_jump(vm, OP_JUMP_IF_FALSE, stmt->line);
      emit_byte(vm, OP_POP, stmt->line);
      emit_stmt(vm, stmt->as.if_.then_branch);
      int else_jump = emit_jump(vm, OP_JUMP, stmt->line);
      patch_jump(vm, then_jump);
      emit_byte(vm, OP_POP, stmt->line);
      emit_stmt(vm, stmt->as.if_.else_branch);
      patch_jump(vm, else_jump);
      break;
    }

    case STMT_WHILE: {
      int loop_start = current_chunk(vm)->count;
      emit_expr(vm, stmt->as.while_.condition);
      int exit_jump = emit_jump(vm, OP_JUMP_IF_FALSE, stmt->line);
      emit_byte(vm, OP_POP, stmt->line);
      emit_stmt(vm, stmt->as.while_.body);
      emit_loop(vm, loop_start, stmt->line);
      patch_jump(vm, exit_jump);
      emit_byte(vm, OP_POP, stmt->line);
      break;
    }

    case STMT_RETURN:
      if (stmt->as.return_.value != nullptr) {
        emit_expr(vm, stmt->as.return_.value);
      } else if (fun->stmt != nullptr &&
                 is_init_name(&fun->stmt->as.function.name)) {
        emit_bytes(vm, OP_GET_LOCAL, 0, stmt->line);
      } else {
        emit_byte(vm, OP_NIL, stmt->line);
      }
      emit_byte(vm, OP_RETURN, stmt->line);
      break;

    case STMT_FUNCTION:
      emit_function(vm, stmt);
      if (fun->scope_depth == 0) {
        emit_bytes(vm, OP_DEFINE_GLOBAL,
                   identifier_constant(vm, &stmt->as.function.name),
                   stmt->line);
      } else {
        emit_add_local(vm, false);
      }
      break;

    case STMT_CLASS: {
      uint8_t name_constant =
          identifier_constant(vm, &stmt->as.class_.name);
      emit_bytes(vm, OP_CLASS, name_constant, stmt->line);

      // Remember how the class binding was stored *before* any super scope.
      bool class_is_local = fun->scope_depth > 0;
      int class_slot = -1;
      if (class_is_local) {
        emit_add_local(vm, false);
        class_slot = fun->local_count - 1;
      } else {
        emit_bytes(vm, OP_DEFINE_GLOBAL, name_constant, stmt->line);
      }

      if (stmt->as.class_.superclass != nullptr) {
        emit_expr(vm, stmt->as.class_.superclass);
        if (class_is_local) {
          emit_bytes(vm, OP_GET_LOCAL, (uint8_t)class_slot, stmt->line);
        } else {
          emit_bytes(vm, OP_GET_GLOBAL, name_constant, stmt->line);
        }
        emit_byte(vm, OP_INHERIT, stmt->line);

        // Synthetic "super" local (captured by methods that use super).
        emit_begin_scope(vm);
        emit_add_local(vm, true);
      }

      // Push class for OP_METHOD (must not use scope_depth here — the super
      // scope would make a global class look local).
      if (class_is_local) {
        emit_bytes(vm, OP_GET_LOCAL, (uint8_t)class_slot, stmt->line);
      } else {
        emit_bytes(vm, OP_GET_GLOBAL, name_constant, stmt->line);
      }

      for (int i = 0; i < stmt->as.class_.method_count; i++) {
        Stmt* method = stmt->as.class_.methods[i];
        emit_function(vm, method);
        emit_bytes(vm, OP_METHOD,
                   identifier_constant(vm, &method->as.function.name),
                   method->line);
      }

      emit_byte(vm, OP_POP, stmt->line); // pop class

      if (stmt->as.class_.superclass != nullptr) {
        emit_end_scope(vm, stmt->line); // pop "super"
      }
      break;
    }
  }
}

static void emit_function(VM* vm, Stmt* stmt) {
  EmitFun fun = {0};
  fun.enclosing = current(vm);
  fun.stmt = stmt;
  fun.function = new_function(vm);
  vm->compiler = &fun;

  fun.function->arity = stmt->as.function.param_count;
  fun.function->name = copy_string(vm, stmt->as.function.name.start,
                                   stmt->as.function.name.length);
  fun.function->upvalue_count = stmt->as.function.upvalue_count;

  // Slot 0: reserved for the closure / receiver.
  emit_add_local(vm, false);
  emit_begin_scope(vm);

  for (int i = 0; i < stmt->as.function.param_count; i++) {
    emit_add_local(vm, false);
  }

  for (int i = 0; i < stmt->as.function.body_count; i++) {
    emit_stmt(vm, stmt->as.function.body[i]);
  }

  if (is_init_name(&stmt->as.function.name)) {
    emit_bytes(vm, OP_GET_LOCAL, 0, stmt->line);
  } else {
    emit_byte(vm, OP_NIL, stmt->line);
  }
  emit_byte(vm, OP_RETURN, stmt->line);

#ifdef DEBUG_PRINT_CODE
  if (!emit_had_error) {
    disassemble_chunk(current_chunk(vm), fun.function->name->chars);
  }
#endif

  ObjFunction* function = fun.function;
  vm->compiler = fun.enclosing;

  // Emit OP_CLOSURE into the enclosing chunk.
  emit_bytes(vm, OP_CLOSURE, make_constant(vm, OBJ_VAL(function)), stmt->line);
  for (int i = 0; i < stmt->as.function.upvalue_count; i++) {
    emit_byte(vm, stmt->as.function.upvalues[i].is_local ? 1 : 0, stmt->line);
    emit_byte(vm, stmt->as.function.upvalues[i].index, stmt->line);
    if (stmt->as.function.upvalues[i].is_local) {
      uint8_t idx = stmt->as.function.upvalues[i].index;
      EmitFun* enclosing = current(vm);
      if (idx < enclosing->local_count) {
        enclosing->locals[idx].is_captured = true;
      }
    }
  }
}

ObjFunction* compile(VM* vm, const char* source) {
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
  script.function = new_function(vm);
  vm->compiler = &script;
  emit_add_local(vm, false); // slot 0

  for (int i = 0; i < program.count; i++) {
    emit_stmt(vm, program.statements[i]);
  }

  emit_byte(vm, OP_NIL, 0);
  emit_byte(vm, OP_RETURN, 0);

#ifdef DEBUG_PRINT_CODE
  if (!emit_had_error) {
    disassemble_chunk(current_chunk(vm), "<script>");
  }
#endif

  ObjFunction* function = script.function;
  vm->compiler = nullptr;
  ast_free_program(&program);
  return emit_had_error ? nullptr : function;
}

void mark_compiler_roots(VM* vm) {
  for (EmitFun* fun = current(vm); fun != nullptr; fun = fun->enclosing) {
    mark_object(vm, (Obj*)fun->function);
  }
}
