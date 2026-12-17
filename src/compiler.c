#include "compiler.h"

#include "ast.h"
#include "debug.h"
#include "memory.h"
#include "parser.h"
#include "resolve.h"

// Bytecode emitter: walks a resolved AST and writes a Chunk.
// Local slots match the resolver's numbering (slot 0 = callee / this).
// Capture flags come from resolve; emit only chooses CLOSE_UPVALUE or POP.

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

struct Compiler {
  Heap* heap;
  EmitFun* current;
  bool had_error;
};

static void set_current(Compiler* c, EmitFun* fun) {
  c->current = fun;
  c->heap->compiler_roots = fun;
}

static Chunk* current_chunk(Compiler* c) {
  return &c->current->function->chunk;
}

static void error_line(Compiler* c, int line, const char* message) {
  fprintf(stderr, "[line %d] Error: %s\n", line, message);
  c->had_error = true;
}

static void emit_byte(Compiler* c, uint8_t byte, int line) {
  write_chunk(c->heap, current_chunk(c), byte, line);
}

static void emit_bytes(Compiler* c, uint8_t b1, uint8_t b2, int line) {
  emit_byte(c, b1, line);
  emit_byte(c, b2, line);
}

static void emit_loop(Compiler* c, int loop_start, int line) {
  emit_byte(c, OP_LOOP, line);
  int offset = current_chunk(c)->count - loop_start + 2;
  if (offset > UINT16_MAX) {
    error_line(c, line, "Loop body too large.");
  }
  emit_byte(c, (uint8_t)((offset >> 8) & 0xff), line);
  emit_byte(c, (uint8_t)(offset & 0xff), line);
}

static int emit_jump(Compiler* c, uint8_t instruction, int line) {
  emit_byte(c, instruction, line);
  emit_byte(c, 0xff, line);
  emit_byte(c, 0xff, line);
  return current_chunk(c)->count - 2;
}

static void patch_jump(Compiler* c, int offset) {
  int jump = current_chunk(c)->count - offset - 2;
  if (jump > UINT16_MAX) {
    error_line(c, 0, "Too much code to jump over.");
  }
  current_chunk(c)->code[offset] = (uint8_t)((jump >> 8) & 0xff);
  current_chunk(c)->code[offset + 1] = (uint8_t)(jump & 0xff);
}

static uint8_t make_constant(Compiler* c, Value value) {
  int constant = add_constant(c->heap, current_chunk(c), value);
  if (constant > UINT8_MAX) {
    error_line(c, 0, "Too many constants in one chunk.");
    return 0;
  }
  return (uint8_t)constant;
}

static uint8_t identifier_constant(Compiler* c, Token* name) {
  return make_constant(
      c, OBJ_VAL(copy_string(c->heap, name->start, name->length)));
}

static void emit_begin_scope(Compiler* c) {
  c->current->scope_depth++;
}

static void emit_end_scope(Compiler* c, int line) {
  EmitFun* fun = c->current;
  while (fun->local_count > 0 &&
         fun->locals[fun->local_count - 1].depth == fun->scope_depth) {
    if (fun->locals[fun->local_count - 1].is_captured) {
      emit_byte(c, OP_CLOSE_UPVALUE, line);
    } else {
      emit_byte(c, OP_POP, line);
    }
    fun->local_count--;
  }
  fun->scope_depth--;
}

static void emit_add_local(Compiler* c, bool is_captured) {
  EmitFun* fun = c->current;
  if (fun->local_count >= UINT8_COUNT) {
    error_line(c, 0, "Too many local variables in function.");
    return;
  }
  EmitLocal* local = &fun->locals[fun->local_count++];
  local->is_captured = is_captured;
  local->depth = fun->scope_depth;
}

static void emit_expr(Compiler* c, Expr* expr);
static void emit_stmt(Compiler* c, Stmt* stmt);
static void emit_function(Compiler* c, Stmt* stmt);

static void emit_named_get(Compiler* c, ResolveInfo* info, Token* name,
                           int line) {
  switch (info->kind) {
    case RESOLVE_LOCAL:
      emit_bytes(c, OP_GET_LOCAL, (uint8_t)info->index, line);
      break;
    case RESOLVE_UPVALUE:
      emit_bytes(c, OP_GET_UPVALUE, (uint8_t)info->index, line);
      break;
    case RESOLVE_GLOBAL:
      emit_bytes(c, OP_GET_GLOBAL, identifier_constant(c, name), line);
      break;
    case RESOLVE_NONE:
      error_line(c, line, "Unresolved variable.");
      break;
  }
}

static void emit_named_set(Compiler* c, ResolveInfo* info, Token* name,
                           int line) {
  switch (info->kind) {
    case RESOLVE_LOCAL:
      emit_bytes(c, OP_SET_LOCAL, (uint8_t)info->index, line);
      break;
    case RESOLVE_UPVALUE:
      emit_bytes(c, OP_SET_UPVALUE, (uint8_t)info->index, line);
      break;
    case RESOLVE_GLOBAL:
      emit_bytes(c, OP_SET_GLOBAL, identifier_constant(c, name), line);
      break;
    case RESOLVE_NONE:
      error_line(c, line, "Unresolved variable.");
      break;
  }
}

static void emit_expr(Compiler* c, Expr* expr) {
  if (expr == nullptr) {
    return;
  }

  switch (expr->type) {
    case EXPR_LITERAL:
      switch (expr->as.literal.kind) {
        case LIT_NIL:
          emit_byte(c, OP_NIL, expr->line);
          break;
        case LIT_BOOL:
          emit_byte(c, expr->as.literal.as.boolean ? OP_TRUE : OP_FALSE,
                    expr->line);
          break;
        case LIT_NUMBER:
          emit_bytes(c, OP_CONSTANT,
                     make_constant(c, NUMBER_VAL(expr->as.literal.as.number)),
                     expr->line);
          break;
        case LIT_STRING: {
          ObjString* s = copy_string(c->heap, expr->as.literal.as.string.start,
                                     expr->as.literal.as.string.length);
          emit_bytes(c, OP_CONSTANT, make_constant(c, OBJ_VAL(s)), expr->line);
          break;
        }
      }
      break;

    case EXPR_GROUPING:
      emit_expr(c, expr->as.grouping.expression);
      break;

    case EXPR_UNARY:
      emit_expr(c, expr->as.unary.right);
      emit_byte(c, expr->as.unary.op == TOKEN_BANG ? OP_NOT : OP_NEGATE,
                expr->line);
      break;

    case EXPR_BINARY: {
      emit_expr(c, expr->as.binary.left);
      emit_expr(c, expr->as.binary.right);
      int line = expr->as.binary.op_line;
      switch (expr->as.binary.op) {
        case TOKEN_BANG_EQUAL:
          emit_bytes(c, OP_EQUAL, OP_NOT, line);
          break;
        case TOKEN_EQUAL_EQUAL:
          emit_byte(c, OP_EQUAL, line);
          break;
        case TOKEN_GREATER:
          emit_byte(c, OP_GREATER, line);
          break;
        case TOKEN_GREATER_EQUAL:
          emit_bytes(c, OP_LESS, OP_NOT, line);
          break;
        case TOKEN_LESS:
          emit_byte(c, OP_LESS, line);
          break;
        case TOKEN_LESS_EQUAL:
          emit_bytes(c, OP_GREATER, OP_NOT, line);
          break;
        case TOKEN_PLUS:
          emit_byte(c, OP_ADD, line);
          break;
        case TOKEN_MINUS:
          emit_byte(c, OP_SUBTRACT, line);
          break;
        case TOKEN_STAR:
          emit_byte(c, OP_MULTIPLY, line);
          break;
        case TOKEN_SLASH:
          emit_byte(c, OP_DIVIDE, line);
          break;
        default:
          break;
      }
      break;
    }

    case EXPR_LOGICAL:
      if (expr->as.logical.op == TOKEN_AND) {
        emit_expr(c, expr->as.logical.left);
        int end = emit_jump(c, OP_JUMP_IF_FALSE, expr->line);
        emit_byte(c, OP_POP, expr->line);
        emit_expr(c, expr->as.logical.right);
        patch_jump(c, end);
      } else {
        emit_expr(c, expr->as.logical.left);
        int else_jump = emit_jump(c, OP_JUMP_IF_FALSE, expr->line);
        int end = emit_jump(c, OP_JUMP, expr->line);
        patch_jump(c, else_jump);
        emit_byte(c, OP_POP, expr->line);
        emit_expr(c, expr->as.logical.right);
        patch_jump(c, end);
      }
      break;

    case EXPR_VARIABLE:
      emit_named_get(c, &expr->resolve, &expr->as.variable.name, expr->line);
      break;

    case EXPR_ASSIGN:
      emit_expr(c, expr->as.assign.value);
      emit_named_set(c, &expr->resolve, &expr->as.assign.name, expr->line);
      break;

    case EXPR_CALL: {
      // Optimize method calls: obj.method(args) → INVOKE
      if (expr->as.call.callee->type == EXPR_GET) {
        Expr* get = expr->as.call.callee;
        emit_expr(c, get->as.get.object);
        for (int i = 0; i < expr->as.call.arg_count; i++) {
          emit_expr(c, expr->as.call.args[i]);
        }
        emit_byte(c, OP_INVOKE, expr->line);
        emit_byte(c, identifier_constant(c, &get->as.get.name), expr->line);
        emit_byte(c, (uint8_t)expr->as.call.arg_count, expr->line);
        break;
      }
      // Optimize super.method(args) → SUPER_INVOKE
      if (expr->as.call.callee->type == EXPR_SUPER) {
        Expr* sup = expr->as.call.callee;
        emit_bytes(c, OP_GET_LOCAL, 0, expr->line); // this
        Token super_tok = {.type = TOKEN_SUPER,
                           .start = "super",
                           .length = 5,
                           .line = expr->line};
        emit_named_get(c, &sup->resolve, &super_tok, expr->line);
        for (int i = 0; i < expr->as.call.arg_count; i++) {
          emit_expr(c, expr->as.call.args[i]);
        }
        emit_byte(c, OP_SUPER_INVOKE, expr->line);
        emit_byte(c, identifier_constant(c, &sup->as.super_.method),
                  expr->line);
        emit_byte(c, (uint8_t)expr->as.call.arg_count, expr->line);
        break;
      }

      emit_expr(c, expr->as.call.callee);
      for (int i = 0; i < expr->as.call.arg_count; i++) {
        emit_expr(c, expr->as.call.args[i]);
      }
      emit_bytes(c, OP_CALL, (uint8_t)expr->as.call.arg_count, expr->line);
      break;
    }

    case EXPR_GET:
      emit_expr(c, expr->as.get.object);
      emit_bytes(c, OP_GET_PROPERTY, identifier_constant(c, &expr->as.get.name),
                 expr->line);
      break;

    case EXPR_SET:
      emit_expr(c, expr->as.set.object);
      emit_expr(c, expr->as.set.value);
      emit_bytes(c, OP_SET_PROPERTY, identifier_constant(c, &expr->as.set.name),
                 expr->line);
      break;

    case EXPR_THIS:
      emit_named_get(c, &expr->resolve, &expr->as.this_.keyword, expr->line);
      break;

    case EXPR_SUPER: {
      emit_bytes(c, OP_GET_LOCAL, 0, expr->line); // this
      Token super_tok = {.type = TOKEN_SUPER,
                         .start = "super",
                         .length = 5,
                         .line = expr->line};
      emit_named_get(c, &expr->resolve, &super_tok, expr->line);
      emit_bytes(c, OP_GET_SUPER,
                 identifier_constant(c, &expr->as.super_.method), expr->line);
      break;
    }
  }
}

static bool is_init_name(Token* name) {
  return name->length == 4 && memcmp(name->start, "init", 4) == 0;
}

static void emit_stmt(Compiler* c, Stmt* stmt) {
  if (stmt == nullptr) {
    return;
  }

  EmitFun* fun = c->current;

  switch (stmt->type) {
    case STMT_EXPRESSION:
      emit_expr(c, stmt->as.expression.expression);
      emit_byte(c, OP_POP, stmt->line);
      break;

    case STMT_PRINT:
      emit_expr(c, stmt->as.print.expression);
      emit_byte(c, OP_PRINT, stmt->line);
      break;

    case STMT_VAR:
      if (stmt->as.var.initializer != nullptr) {
        emit_expr(c, stmt->as.var.initializer);
      } else {
        emit_byte(c, OP_NIL, stmt->line);
      }
      if (fun->scope_depth == 0) {
        emit_bytes(c, OP_DEFINE_GLOBAL,
                   identifier_constant(c, &stmt->as.var.name), stmt->line);
      } else {
        emit_add_local(c, stmt->as.var.binding.is_captured);
      }
      break;

    case STMT_BLOCK:
      emit_begin_scope(c);
      for (int i = 0; i < stmt->as.block.count; i++) {
        emit_stmt(c, stmt->as.block.statements[i]);
      }
      emit_end_scope(c, stmt->line);
      break;

    case STMT_IF: {
      emit_expr(c, stmt->as.if_.condition);
      int then_jump = emit_jump(c, OP_JUMP_IF_FALSE, stmt->line);
      emit_byte(c, OP_POP, stmt->line);
      emit_stmt(c, stmt->as.if_.then_branch);
      int else_jump = emit_jump(c, OP_JUMP, stmt->line);
      patch_jump(c, then_jump);
      emit_byte(c, OP_POP, stmt->line);
      emit_stmt(c, stmt->as.if_.else_branch);
      patch_jump(c, else_jump);
      break;
    }

    case STMT_WHILE: {
      int loop_start = current_chunk(c)->count;
      emit_expr(c, stmt->as.while_.condition);
      int exit_jump = emit_jump(c, OP_JUMP_IF_FALSE, stmt->line);
      emit_byte(c, OP_POP, stmt->line);
      emit_stmt(c, stmt->as.while_.body);
      emit_loop(c, loop_start, stmt->line);
      patch_jump(c, exit_jump);
      emit_byte(c, OP_POP, stmt->line);
      break;
    }

    case STMT_RETURN:
      if (stmt->as.return_.value != nullptr) {
        emit_expr(c, stmt->as.return_.value);
      } else if (fun->stmt != nullptr &&
                 is_init_name(&fun->stmt->as.function.name)) {
        emit_bytes(c, OP_GET_LOCAL, 0, stmt->line);
      } else {
        emit_byte(c, OP_NIL, stmt->line);
      }
      emit_byte(c, OP_RETURN, stmt->line);
      break;

    case STMT_FUNCTION:
      emit_function(c, stmt);
      if (fun->scope_depth == 0) {
        emit_bytes(c, OP_DEFINE_GLOBAL,
                   identifier_constant(c, &stmt->as.function.name), stmt->line);
      } else {
        emit_add_local(c, stmt->as.function.binding.is_captured);
      }
      break;

    case STMT_CLASS: {
      uint8_t name_constant = identifier_constant(c, &stmt->as.class_.name);
      emit_bytes(c, OP_CLASS, name_constant, stmt->line);

      // Remember how the class binding was stored *before* any super scope.
      bool class_is_local = fun->scope_depth > 0;
      int class_slot = -1;
      if (class_is_local) {
        emit_add_local(c, stmt->as.class_.binding.is_captured);
        class_slot = fun->local_count - 1;
      } else {
        emit_bytes(c, OP_DEFINE_GLOBAL, name_constant, stmt->line);
      }

      if (stmt->as.class_.superclass != nullptr) {
        emit_expr(c, stmt->as.class_.superclass);
        if (class_is_local) {
          emit_bytes(c, OP_GET_LOCAL, (uint8_t)class_slot, stmt->line);
        } else {
          emit_bytes(c, OP_GET_GLOBAL, name_constant, stmt->line);
        }
        emit_byte(c, OP_INHERIT, stmt->line);

        // Synthetic "super" local. Resolve marks it captured so this
        // scope still ends with OP_CLOSE_UPVALUE.
        emit_begin_scope(c);
        emit_add_local(c, stmt->as.class_.super_binding.is_captured);
      }

      // Push class for OP_METHOD (must not use scope_depth here — the super
      // scope would make a global class look local).
      if (class_is_local) {
        emit_bytes(c, OP_GET_LOCAL, (uint8_t)class_slot, stmt->line);
      } else {
        emit_bytes(c, OP_GET_GLOBAL, name_constant, stmt->line);
      }

      for (int i = 0; i < stmt->as.class_.method_count; i++) {
        Stmt* method = stmt->as.class_.methods[i];
        emit_function(c, method);
        emit_bytes(c, OP_METHOD,
                   identifier_constant(c, &method->as.function.name),
                   method->line);
      }

      emit_byte(c, OP_POP, stmt->line); // pop class

      if (stmt->as.class_.superclass != nullptr) {
        emit_end_scope(c, stmt->line); // pop "super"
      }
      break;
    }
  }
}

static void emit_function(Compiler* c, Stmt* stmt) {
  EmitFun fun = {0};
  fun.enclosing = c->current;
  fun.stmt = stmt;
  fun.function = new_function(c->heap);
  set_current(c, &fun);

  fun.function->arity = stmt->as.function.param_count;
  fun.function->name = copy_string(c->heap, stmt->as.function.name.start,
                                   stmt->as.function.name.length);
  fun.function->upvalue_count = stmt->as.function.upvalue_count;

  // Slot 0: reserved for the closure / receiver.
  emit_add_local(c, stmt->as.function.callee.is_captured);
  emit_begin_scope(c);

  for (int i = 0; i < stmt->as.function.param_count; i++) {
    emit_add_local(c, stmt->as.function.param_bindings[i].is_captured);
  }

  for (int i = 0; i < stmt->as.function.body_count; i++) {
    emit_stmt(c, stmt->as.function.body[i]);
  }

  if (is_init_name(&stmt->as.function.name)) {
    emit_bytes(c, OP_GET_LOCAL, 0, stmt->line);
  } else {
    emit_byte(c, OP_NIL, stmt->line);
  }
  emit_byte(c, OP_RETURN, stmt->line);

#ifdef DEBUG_PRINT_CODE
  if (!c->had_error) {
    disassemble_chunk(current_chunk(c), fun.function->name->chars);
  }
#endif

  ObjFunction* function = fun.function;
  set_current(c, fun.enclosing);

  // Emit OP_CLOSURE into the enclosing chunk.
  emit_bytes(c, OP_CLOSURE, make_constant(c, OBJ_VAL(function)), stmt->line);
  for (int i = 0; i < stmt->as.function.upvalue_count; i++) {
    emit_byte(c, stmt->as.function.upvalues[i].is_local ? 1 : 0, stmt->line);
    emit_byte(c, stmt->as.function.upvalues[i].index, stmt->line);
  }
}

ObjFunction* compile(Heap* heap, const char* source) {
  AstProgram program = {0};
  Compiler compiler = {.heap = heap, .current = nullptr, .had_error = false};

  if (!parse(source, &program)) {
    return nullptr;
  }
  if (!resolve(&program)) {
    ast_free_program(&program);
    return nullptr;
  }

  EmitFun script = {0};
  script.function = new_function(heap);
  set_current(&compiler, &script);
  emit_add_local(&compiler, false); // slot 0

  for (int i = 0; i < program.count; i++) {
    emit_stmt(&compiler, program.statements[i]);
  }

  emit_byte(&compiler, OP_NIL, 0);
  emit_byte(&compiler, OP_RETURN, 0);

#ifdef DEBUG_PRINT_CODE
  if (!compiler.had_error) {
    disassemble_chunk(current_chunk(&compiler), "<script>");
  }
#endif

  ObjFunction* function = script.function;
  set_current(&compiler, nullptr);
  ast_free_program(&program);
  return compiler.had_error ? nullptr : function;
}

void mark_compiler_roots(Heap* heap) {
  for (EmitFun* fun = (EmitFun*)heap->compiler_roots; fun != nullptr;
       fun = fun->enclosing) {
    mark_object(heap, (Obj*)fun->function);
  }
}
