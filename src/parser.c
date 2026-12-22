#include "parser.h"

#include "ast_alloc.h"
#include "memory.h" // GROW_CAPACITY
#include "scanner.h"

typedef struct {
  Scanner scanner;
  Arena* arena;
  Token current;
  Token previous;
  bool had_error;
  bool panic_mode;
} Parser;

typedef enum {
  PREC_NONE,
  PREC_ASSIGNMENT,
  PREC_OR,
  PREC_AND,
  PREC_EQUALITY,
  PREC_COMPARISON,
  PREC_TERM,
  PREC_FACTOR,
  PREC_UNARY,
  PREC_CALL,
  PREC_PRIMARY,
} Precedence;

typedef Expr* (*PrefixParseFn)(Parser* parser, bool can_assign);
typedef Expr* (*InfixParseFn)(Parser* parser, Expr* left, bool can_assign);

typedef struct {
  PrefixParseFn prefix;
  InfixParseFn infix;
  Precedence precedence;
} ParseRule;

static void error_at(Parser* parser, Token* token, const char* message) {
  if (parser->panic_mode) {
    return;
  }
  parser->panic_mode = true;
  fprintf(stderr, "[line %d] Error", token->line);

  if (token->type == TOKEN_EOF) {
    fprintf(stderr, " at end");
  } else if (token->type == TOKEN_ERROR) {
    // nothing
  } else {
    fprintf(stderr, " at '%.*s'", token->length, token->start);
  }

  fprintf(stderr, ": %s\n", message);
  parser->had_error = true;
}

static void error(Parser* parser, const char* message) {
  error_at(parser, &parser->previous, message);
}

static void error_at_current(Parser* parser, const char* message) {
  error_at(parser, &parser->current, message);
}

static void advance(Parser* parser) {
  parser->previous = parser->current;

  for (;;) {
    parser->current = scan_token(&parser->scanner);
    if (parser->current.type != TOKEN_ERROR) {
      break;
    }
    error_at_current(parser, parser->current.start);
  }
}

static void consume(Parser* parser, TokenType type, const char* message) {
  if (parser->current.type == type) {
    advance(parser);
    return;
  }
  error_at_current(parser, message);
}

static bool check(Parser* parser, TokenType type) {
  return parser->current.type == type;
}

static bool match(Parser* parser, TokenType type) {
  if (!check(parser, type)) {
    return false;
  }
  advance(parser);
  return true;
}

static Expr* expression(Parser* parser);
static Expr* parse_precedence(Parser* parser, Precedence precedence);
static Stmt* declaration(Parser* parser);
static Stmt* statement(Parser* parser);
static ParseRule* get_rule(TokenType type);

static Expr* literal_expr(Parser* parser, bool can_assign) {
  (void)can_assign;
  Expr* expr = ast_new_expr(parser->arena, EXPR_LITERAL, parser->previous.line);
  switch (parser->previous.type) {
    case TOKEN_FALSE:
      expr->as.literal.kind = LIT_BOOL;
      expr->as.literal.as.boolean = false;
      break;
    case TOKEN_TRUE:
      expr->as.literal.kind = LIT_BOOL;
      expr->as.literal.as.boolean = true;
      break;
    case TOKEN_NIL:
      expr->as.literal.kind = LIT_NIL;
      break;
    case TOKEN_NUMBER: {
      expr->as.literal.kind = LIT_NUMBER;
      char* end = nullptr;
      expr->as.literal.as.number = strtod(parser->previous.start, &end);
      break;
    }
    case TOKEN_STRING:
      expr->as.literal.kind = LIT_STRING;
      // Strip quotes; lexer leaves them in the lexeme.
      expr->as.literal.as.string.start = parser->previous.start + 1;
      expr->as.literal.as.string.length = parser->previous.length - 2;
      break;
    default:
      error(parser, "Invalid literal.");
      break;
  }
  return expr;
}

static Expr* grouping(Parser* parser, bool can_assign) {
  (void)can_assign;
  Expr* expr =
      ast_new_expr(parser->arena, EXPR_GROUPING, parser->previous.line);
  expr->as.grouping.expression = expression(parser);
  consume(parser, TOKEN_RIGHT_PAREN, "Expect ')' after expression.");
  return expr;
}

static Expr* unary(Parser* parser, bool can_assign) {
  (void)can_assign;
  TokenType op = parser->previous.type;
  int line = parser->previous.line;
  Expr* right = parse_precedence(parser, PREC_UNARY);
  Expr* expr = ast_new_expr(parser->arena, EXPR_UNARY, line);
  expr->as.unary.op = op;
  expr->as.unary.right = right;
  return expr;
}

static Expr* binary(Parser* parser, Expr* left, bool can_assign) {
  (void)can_assign;
  TokenType op = parser->previous.type;
  int line = parser->previous.line;
  ParseRule* rule = get_rule(op);
  Expr* right = parse_precedence(parser, (Precedence)(rule->precedence + 1));
  Expr* expr = ast_new_expr(parser->arena, EXPR_BINARY, left->line);
  expr->as.binary.left = left;
  expr->as.binary.op = op;
  expr->as.binary.right = right;
  expr->as.binary.op_line = line;
  return expr;
}

static Expr* and_(Parser* parser, Expr* left, bool can_assign) {
  (void)can_assign;
  Expr* expr = ast_new_expr(parser->arena, EXPR_LOGICAL, left->line);
  expr->as.logical.left = left;
  expr->as.logical.op = TOKEN_AND;
  expr->as.logical.right = parse_precedence(parser, PREC_AND);
  return expr;
}

static Expr* or_(Parser* parser, Expr* left, bool can_assign) {
  (void)can_assign;
  Expr* expr = ast_new_expr(parser->arena, EXPR_LOGICAL, left->line);
  expr->as.logical.left = left;
  expr->as.logical.op = TOKEN_OR;
  expr->as.logical.right = parse_precedence(parser, PREC_OR);
  return expr;
}

static Expr* call_finish(Parser* parser, Expr* callee) {
  Expr** args = nullptr;
  int arg_count = 0;
  int arg_capacity = 0;

  if (!check(parser, TOKEN_RIGHT_PAREN)) {
    do {
      if (arg_count >= 255) {
        error(parser, "Can't have more than 255 arguments.");
      }
      if (arg_capacity < arg_count + 1) {
        int old = arg_capacity;
        arg_capacity = GROW_CAPACITY(old);
        args = AST_GROW_ARRAY(parser->arena, Expr*, args, old, arg_capacity);
      }
      args[arg_count++] = expression(parser);
    } while (match(parser, TOKEN_COMMA));
  }

  consume(parser, TOKEN_RIGHT_PAREN, "Expect ')' after arguments.");

  // Shrink to exact size for simpler ownership.
  if (arg_capacity != arg_count) {
    args = AST_GROW_ARRAY(parser->arena, Expr*, args, arg_capacity, arg_count);
  }

  Expr* expr = ast_new_expr(parser->arena, EXPR_CALL, callee->line);
  expr->as.call.callee = callee;
  expr->as.call.args = args;
  expr->as.call.arg_count = arg_count;
  return expr;
}

static Expr* dot(Parser* parser, Expr* left, bool can_assign) {
  consume(parser, TOKEN_IDENTIFIER, "Expect property name after '.'.");
  Token name = parser->previous;

  if (can_assign && match(parser, TOKEN_EQUAL)) {
    Expr* value = expression(parser);
    Expr* expr = ast_new_expr(parser->arena, EXPR_SET, left->line);
    expr->as.set.object = left;
    expr->as.set.name = name;
    expr->as.set.value = value;
    return expr;
  }

  Expr* expr = ast_new_expr(parser->arena, EXPR_GET, left->line);
  expr->as.get.object = left;
  expr->as.get.name = name;
  return expr;
}

static Expr* call(Parser* parser, Expr* left, bool can_assign) {
  (void)can_assign;
  return call_finish(parser, left);
}

static Expr* variable(Parser* parser, bool can_assign) {
  Token name = parser->previous;
  if (can_assign && match(parser, TOKEN_EQUAL)) {
    Expr* value = expression(parser);
    Expr* expr = ast_new_expr(parser->arena, EXPR_ASSIGN, name.line);
    expr->as.assign.name = name;
    expr->as.assign.value = value;
    return expr;
  }

  Expr* expr = ast_new_expr(parser->arena, EXPR_VARIABLE, name.line);
  expr->as.variable.name = name;
  return expr;
}

static Expr* this_(Parser* parser, bool can_assign) {
  (void)can_assign;
  Expr* expr = ast_new_expr(parser->arena, EXPR_THIS, parser->previous.line);
  expr->as.this_.keyword = parser->previous;
  return expr;
}

static Expr* super_(Parser* parser, bool can_assign) {
  (void)can_assign;
  Token keyword = parser->previous;
  consume(parser, TOKEN_DOT, "Expect '.' after 'super'.");
  consume(parser, TOKEN_IDENTIFIER, "Expect superclass method name.");
  Token method = parser->previous;
  Expr* expr = ast_new_expr(parser->arena, EXPR_SUPER, keyword.line);
  expr->as.super_.keyword = keyword;
  expr->as.super_.method = method;
  return expr;
}

static ParseRule rules[] = {
    [TOKEN_LEFT_PAREN] = {grouping, call, PREC_CALL},
    [TOKEN_RIGHT_PAREN] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_LEFT_BRACE] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_RIGHT_BRACE] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_COMMA] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_DOT] = {nullptr, dot, PREC_CALL},
    [TOKEN_MINUS] = {unary, binary, PREC_TERM},
    [TOKEN_PLUS] = {nullptr, binary, PREC_TERM},
    [TOKEN_SEMICOLON] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_SLASH] = {nullptr, binary, PREC_FACTOR},
    [TOKEN_STAR] = {nullptr, binary, PREC_FACTOR},
    [TOKEN_BANG] = {unary, nullptr, PREC_NONE},
    [TOKEN_BANG_EQUAL] = {nullptr, binary, PREC_EQUALITY},
    [TOKEN_EQUAL] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_EQUAL_EQUAL] = {nullptr, binary, PREC_EQUALITY},
    [TOKEN_GREATER] = {nullptr, binary, PREC_COMPARISON},
    [TOKEN_GREATER_EQUAL] = {nullptr, binary, PREC_COMPARISON},
    [TOKEN_LESS] = {nullptr, binary, PREC_COMPARISON},
    [TOKEN_LESS_EQUAL] = {nullptr, binary, PREC_COMPARISON},
    [TOKEN_IDENTIFIER] = {variable, nullptr, PREC_NONE},
    [TOKEN_STRING] = {literal_expr, nullptr, PREC_NONE},
    [TOKEN_NUMBER] = {literal_expr, nullptr, PREC_NONE},
    [TOKEN_AND] = {nullptr, and_, PREC_AND},
    [TOKEN_CLASS] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_ELSE] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_FALSE] = {literal_expr, nullptr, PREC_NONE},
    [TOKEN_FOR] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_FUN] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_IF] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_NIL] = {literal_expr, nullptr, PREC_NONE},
    [TOKEN_OR] = {nullptr, or_, PREC_OR},
    [TOKEN_PRINT] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_RETURN] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_SUPER] = {super_, nullptr, PREC_NONE},
    [TOKEN_THIS] = {this_, nullptr, PREC_NONE},
    [TOKEN_TRUE] = {literal_expr, nullptr, PREC_NONE},
    [TOKEN_VAR] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_WHILE] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_ERROR] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_EOF] = {nullptr, nullptr, PREC_NONE},
};

static ParseRule* get_rule(TokenType type) {
  return &rules[type];
}

static Expr* parse_precedence(Parser* parser, Precedence precedence) {
  advance(parser);
  PrefixParseFn prefix_rule = get_rule(parser->previous.type)->prefix;
  if (prefix_rule == nullptr) {
    error(parser, "Expect expression.");
    return ast_new_expr(parser->arena, EXPR_LITERAL, parser->previous.line);
  }

  bool can_assign = precedence <= PREC_ASSIGNMENT;
  Expr* expr = prefix_rule(parser, can_assign);

  while (precedence <= get_rule(parser->current.type)->precedence) {
    advance(parser);
    InfixParseFn infix_rule = get_rule(parser->previous.type)->infix;
    expr = infix_rule(parser, expr, can_assign);
  }

  if (can_assign && match(parser, TOKEN_EQUAL)) {
    error(parser, "Invalid assignment target.");
  }

  return expr;
}

static Expr* expression(Parser* parser) {
  return parse_precedence(parser, PREC_ASSIGNMENT);
}

static void synchronize(Parser* parser) {
  parser->panic_mode = false;

  while (parser->current.type != TOKEN_EOF) {
    if (parser->previous.type == TOKEN_SEMICOLON) {
      return;
    }
    switch (parser->current.type) {
      case TOKEN_CLASS:
      case TOKEN_FUN:
      case TOKEN_VAR:
      case TOKEN_FOR:
      case TOKEN_IF:
      case TOKEN_WHILE:
      case TOKEN_PRINT:
      case TOKEN_RETURN:
        return;
      default:;
    }
    advance(parser);
  }
}

static Stmt* block_statement(Parser* parser) {
  Stmt** statements = nullptr;
  int count = 0;
  int capacity = 0;

  while (!check(parser, TOKEN_RIGHT_BRACE) && !check(parser, TOKEN_EOF)) {
    if (capacity < count + 1) {
      int old = capacity;
      capacity = GROW_CAPACITY(old);
      statements =
          AST_GROW_ARRAY(parser->arena, Stmt*, statements, old, capacity);
    }
    statements[count++] = declaration(parser);
  }

  consume(parser, TOKEN_RIGHT_BRACE, "Expect '}' after block.");

  if (capacity != count) {
    statements =
        AST_GROW_ARRAY(parser->arena, Stmt*, statements, capacity, count);
  }

  Stmt* stmt = ast_new_stmt(parser->arena, STMT_BLOCK, parser->previous.line);
  stmt->as.block.statements = statements;
  stmt->as.block.count = count;
  return stmt;
}

static Stmt* print_statement(Parser* parser) {
  Expr* value = expression(parser);
  consume(parser, TOKEN_SEMICOLON, "Expect ';' after value.");
  Stmt* stmt = ast_new_stmt(parser->arena, STMT_PRINT, parser->previous.line);
  stmt->as.print.expression = value;
  return stmt;
}

static Stmt* expression_statement(Parser* parser) {
  Expr* expr = expression(parser);
  consume(parser, TOKEN_SEMICOLON, "Expect ';' after expression.");
  Stmt* stmt = ast_new_stmt(parser->arena, STMT_EXPRESSION, expr->line);
  stmt->as.expression.expression = expr;
  return stmt;
}

static Stmt* if_statement(Parser* parser) {
  consume(parser, TOKEN_LEFT_PAREN, "Expect '(' after 'if'.");
  Expr* condition = expression(parser);
  consume(parser, TOKEN_RIGHT_PAREN, "Expect ')' after condition.");

  Stmt* then_branch = statement(parser);
  Stmt* else_branch = nullptr;
  if (match(parser, TOKEN_ELSE)) {
    else_branch = statement(parser);
  }

  Stmt* stmt = ast_new_stmt(parser->arena, STMT_IF, condition->line);
  stmt->as.if_.condition = condition;
  stmt->as.if_.then_branch = then_branch;
  stmt->as.if_.else_branch = else_branch;
  return stmt;
}

static Stmt* return_statement(Parser* parser) {
  Token keyword = parser->previous;
  Expr* value = nullptr;
  if (!check(parser, TOKEN_SEMICOLON)) {
    value = expression(parser);
  }
  consume(parser, TOKEN_SEMICOLON, "Expect ';' after return value.");
  Stmt* stmt = ast_new_stmt(parser->arena, STMT_RETURN, keyword.line);
  stmt->as.return_.keyword = keyword;
  stmt->as.return_.value = value;
  return stmt;
}

static Stmt* while_statement(Parser* parser) {
  consume(parser, TOKEN_LEFT_PAREN, "Expect '(' after 'while'.");
  Expr* condition = expression(parser);
  consume(parser, TOKEN_RIGHT_PAREN, "Expect ')' after condition.");
  Stmt* body = statement(parser);

  Stmt* stmt = ast_new_stmt(parser->arena, STMT_WHILE, condition->line);
  stmt->as.while_.condition = condition;
  stmt->as.while_.body = body;
  return stmt;
}

static Stmt* for_statement(Parser* parser) {
  // Desugar to a while loop inside a block, matching the book semantics.
  consume(parser, TOKEN_LEFT_PAREN, "Expect '(' after 'for'.");

  Stmt* initializer = nullptr;
  if (match(parser, TOKEN_SEMICOLON)) {
    initializer = nullptr;
  } else if (match(parser, TOKEN_VAR)) {
    // Inline var declaration (same as var_declaration but we already ate VAR).
    consume(parser, TOKEN_IDENTIFIER, "Expect variable name.");
    Token name = parser->previous;
    Expr* init = nullptr;
    if (match(parser, TOKEN_EQUAL)) {
      init = expression(parser);
    }
    consume(parser, TOKEN_SEMICOLON, "Expect ';' after variable declaration.");
    initializer = ast_new_stmt(parser->arena, STMT_VAR, name.line);
    initializer->as.var.name = name;
    initializer->as.var.initializer = init;
  } else {
    initializer = expression_statement(parser);
  }

  Expr* condition = nullptr;
  if (!check(parser, TOKEN_SEMICOLON)) {
    condition = expression(parser);
  }
  consume(parser, TOKEN_SEMICOLON, "Expect ';' after loop condition.");

  Expr* increment = nullptr;
  if (!check(parser, TOKEN_RIGHT_PAREN)) {
    increment = expression(parser);
  }
  consume(parser, TOKEN_RIGHT_PAREN, "Expect ')' after for clauses.");

  Stmt* body = statement(parser);

  if (increment != nullptr) {
    Stmt* incr_stmt =
        ast_new_stmt(parser->arena, STMT_EXPRESSION, increment->line);
    incr_stmt->as.expression.expression = increment;

    Stmt** stmts = AST_ALLOCATE(parser->arena, Stmt*, 2);
    stmts[0] = body;
    stmts[1] = incr_stmt;
    Stmt* block = ast_new_stmt(parser->arena, STMT_BLOCK, body->line);
    block->as.block.statements = stmts;
    block->as.block.count = 2;
    body = block;
  }

  if (condition == nullptr) {
    condition = ast_new_expr(parser->arena, EXPR_LITERAL, body->line);
    condition->as.literal.kind = LIT_BOOL;
    condition->as.literal.as.boolean = true;
  }

  Stmt* while_stmt = ast_new_stmt(parser->arena, STMT_WHILE, body->line);
  while_stmt->as.while_.condition = condition;
  while_stmt->as.while_.body = body;
  body = while_stmt;

  if (initializer != nullptr) {
    Stmt** stmts = AST_ALLOCATE(parser->arena, Stmt*, 2);
    stmts[0] = initializer;
    stmts[1] = body;
    Stmt* block = ast_new_stmt(parser->arena, STMT_BLOCK, initializer->line);
    block->as.block.statements = stmts;
    block->as.block.count = 2;
    body = block;
  }

  return body;
}

static Stmt* statement(Parser* parser) {
  if (match(parser, TOKEN_PRINT)) {
    return print_statement(parser);
  }
  if (match(parser, TOKEN_FOR)) {
    return for_statement(parser);
  }
  if (match(parser, TOKEN_IF)) {
    return if_statement(parser);
  }
  if (match(parser, TOKEN_RETURN)) {
    return return_statement(parser);
  }
  if (match(parser, TOKEN_WHILE)) {
    return while_statement(parser);
  }
  if (match(parser, TOKEN_LEFT_BRACE)) {
    return block_statement(parser);
  }
  return expression_statement(parser);
}

static Stmt* var_declaration(Parser* parser) {
  consume(parser, TOKEN_IDENTIFIER, "Expect variable name.");
  Token name = parser->previous;

  Expr* initializer = nullptr;
  if (match(parser, TOKEN_EQUAL)) {
    initializer = expression(parser);
  }
  consume(parser, TOKEN_SEMICOLON, "Expect ';' after variable declaration.");

  Stmt* stmt = ast_new_stmt(parser->arena, STMT_VAR, name.line);
  stmt->as.var.name = name;
  stmt->as.var.initializer = initializer;
  return stmt;
}

static Stmt* function_body(Parser* parser, Token name, const char* kind) {
  consume(parser, TOKEN_LEFT_PAREN, "Expect '(' after function name.");

  Token* params = nullptr;
  int param_count = 0;
  int param_capacity = 0;

  if (!check(parser, TOKEN_RIGHT_PAREN)) {
    do {
      if (param_count >= 255) {
        error_at_current(parser, "Can't have more than 255 parameters.");
      }
      if (param_capacity < param_count + 1) {
        int old = param_capacity;
        param_capacity = GROW_CAPACITY(old);
        params =
            AST_GROW_ARRAY(parser->arena, Token, params, old, param_capacity);
      }
      consume(parser, TOKEN_IDENTIFIER, "Expect parameter name.");
      params[param_count++] = parser->previous;
    } while (match(parser, TOKEN_COMMA));
  }
  consume(parser, TOKEN_RIGHT_PAREN, "Expect ')' after parameters.");
  consume(parser, TOKEN_LEFT_BRACE, "Expect '{' before function body.");

  Stmt* body_block = block_statement(parser);

  // Flatten the block into the function node for simpler resolve/emit.
  Stmt* stmt = ast_new_stmt(parser->arena, STMT_FUNCTION, name.line);
  stmt->as.function.name = name;
  if (param_capacity != param_count) {
    params = AST_GROW_ARRAY(parser->arena, Token, params, param_capacity,
                            param_count);
  }
  stmt->as.function.params = params;
  stmt->as.function.param_count = param_count;
  stmt->as.function.body = body_block->as.block.statements;
  stmt->as.function.body_count = body_block->as.block.count;
  // Steal the statements array. The empty block shell stays in the arena
  // until ast_free_program.
  body_block->as.block.statements = nullptr;
  body_block->as.block.count = 0;

  (void)kind;
  return stmt;
}

static Stmt* fun_declaration(Parser* parser) {
  consume(parser, TOKEN_IDENTIFIER, "Expect function name.");
  Token name = parser->previous;
  return function_body(parser, name, "function");
}

static Stmt* class_declaration(Parser* parser) {
  consume(parser, TOKEN_IDENTIFIER, "Expect class name.");
  Token name = parser->previous;

  Expr* superclass = nullptr;
  if (match(parser, TOKEN_LESS)) {
    consume(parser, TOKEN_IDENTIFIER, "Expect superclass name.");
    superclass =
        ast_new_expr(parser->arena, EXPR_VARIABLE, parser->previous.line);
    superclass->as.variable.name = parser->previous;
  }

  consume(parser, TOKEN_LEFT_BRACE, "Expect '{' before class body.");

  Stmt** methods = nullptr;
  int method_count = 0;
  int method_capacity = 0;

  while (!check(parser, TOKEN_RIGHT_BRACE) && !check(parser, TOKEN_EOF)) {
    consume(parser, TOKEN_IDENTIFIER, "Expect method name.");
    Token method_name = parser->previous;
    Stmt* method = function_body(parser, method_name, "method");

    if (method_capacity < method_count + 1) {
      int old = method_capacity;
      method_capacity = GROW_CAPACITY(old);
      methods =
          AST_GROW_ARRAY(parser->arena, Stmt*, methods, old, method_capacity);
    }
    methods[method_count++] = method;
  }

  consume(parser, TOKEN_RIGHT_BRACE, "Expect '}' after class body.");

  if (method_capacity != method_count) {
    methods = AST_GROW_ARRAY(parser->arena, Stmt*, methods, method_capacity,
                             method_count);
  }

  Stmt* stmt = ast_new_stmt(parser->arena, STMT_CLASS, name.line);
  stmt->as.class_.name = name;
  stmt->as.class_.superclass = superclass;
  stmt->as.class_.methods = methods;
  stmt->as.class_.method_count = method_count;
  return stmt;
}

static Stmt* declaration(Parser* parser) {
  Stmt* stmt;
  if (match(parser, TOKEN_CLASS)) {
    stmt = class_declaration(parser);
  } else if (match(parser, TOKEN_FUN)) {
    stmt = fun_declaration(parser);
  } else if (match(parser, TOKEN_VAR)) {
    stmt = var_declaration(parser);
  } else {
    stmt = statement(parser);
  }

  if (parser->panic_mode) {
    synchronize(parser);
  }
  return stmt;
}

bool parse(const char* source, AstProgram* out) {
  Parser parser = {0};

  init_scanner(&parser.scanner, source);
  advance(&parser);

  // *out must be fresh or already released with ast_free_program.
  // Do not destroy first: an uninitialized AstProgram has no valid arena.
  arena_init(&out->arena);
  parser.arena = &out->arena;
  out->statements = nullptr;
  out->count = 0;
  out->capacity = 0;

  while (!match(&parser, TOKEN_EOF)) {
    if (out->capacity < out->count + 1) {
      int old = out->capacity;
      out->capacity = GROW_CAPACITY(old);
      out->statements = AST_GROW_ARRAY(parser.arena, Stmt*, out->statements,
                                       old, out->capacity);
    }
    out->statements[out->count++] = declaration(&parser);
  }

  if (parser.had_error) {
    ast_free_program(out);
    return false;
  }
  return true;
}
