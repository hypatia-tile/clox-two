#ifndef CLOX_AST_H
#define CLOX_AST_H

#include "ast_alloc.h"
#include "common.h"
#include "scanner.h"

// Where a name was resolved. Filled by pass 2 (resolve), read by emit.
typedef enum {
  RESOLVE_NONE,    // not yet resolved / not a variable
  RESOLVE_LOCAL,   // stack slot relative to frame
  RESOLVE_UPVALUE, // closed-over local
  RESOLVE_GLOBAL,  // global name (constant index filled at emit time)
} ResolveKind;

// Unused ResolveInfo.index (globals, or not yet resolved).
enum { RESOLVE_INDEX_NONE = -1 };

typedef struct {
  ResolveKind kind;
  int index; // local slot, upvalue index, or RESOLVE_INDEX_NONE for global
} ResolveInfo;

// Unbound LocalBinding.slot. Slot 0 is the callee / receiver, so 0 cannot
// mean "not a local".
enum { LOCAL_SLOT_NONE = -1 };

// Filled by resolve for a name bound in a local scope.
// slot == LOCAL_SLOT_NONE means the name is not a local binding.
typedef struct {
  int slot;
  bool is_captured;
} LocalBinding;

typedef enum {
  EXPR_BINARY,
  EXPR_CALL,
  EXPR_GET,
  EXPR_GROUPING,
  EXPR_LITERAL,
  EXPR_LOGICAL,
  EXPR_SET,
  EXPR_SUPER,
  EXPR_THIS,
  EXPR_UNARY,
  EXPR_VARIABLE,
  EXPR_ASSIGN,
} ExprType;

typedef enum {
  LIT_NIL,
  LIT_BOOL,
  LIT_NUMBER,
  LIT_STRING,
} LiteralKind;

typedef struct Expr Expr;
typedef struct Stmt Stmt;

typedef struct {
  LiteralKind kind;
  union {
    bool boolean;
    double number;
    // Points into source for strings; compiler copies into ObjString.
    struct {
      const char* start;
      int length;
    } string;
  } as;
} LiteralValue;

struct Expr {
  ExprType type;
  int line;
  ResolveInfo resolve; // meaningful for VARIABLE / ASSIGN / THIS / SUPER

  union {
    struct {
      Expr* left;
      TokenType op;
      Expr* right;
      int op_line;
    } binary;

    struct {
      Expr* callee;
      Expr** args;
      int arg_count;
    } call;

    struct {
      Expr* object;
      Token name;
    } get;

    struct {
      Expr* expression;
    } grouping;

    LiteralValue literal;

    struct {
      Expr* left;
      TokenType op; // TOKEN_AND or TOKEN_OR
      Expr* right;
    } logical;

    struct {
      Expr* object;
      Token name;
      Expr* value;
    } set;

    struct {
      Token keyword;
      Token method;
    } super_;

    struct {
      Token keyword;
    } this_;

    struct {
      TokenType op;
      Expr* right;
    } unary;

    struct {
      Token name;
    } variable;

    struct {
      Token name;
      Expr* value;
    } assign;
  } as;
};

typedef enum {
  STMT_BLOCK,
  STMT_CLASS,
  STMT_EXPRESSION,
  STMT_FUNCTION,
  STMT_IF,
  STMT_PRINT,
  STMT_RETURN,
  STMT_VAR,
  STMT_WHILE,
} StmtType;

struct Stmt {
  StmtType type;
  int line;

  union {
    struct {
      Stmt** statements;
      int count;
    } block;

    struct {
      Token name;
      Expr* superclass; // VARIABLE expr or nullptr
      Stmt** methods;   // STMT_FUNCTION nodes
      int method_count;
      LocalBinding binding;       // class name in the enclosing scope
      LocalBinding super_binding; // synthetic "super" local, if any
    } class_;

    struct {
      Expr* expression;
    } expression;

    struct {
      Token name;
      Token* params;
      int param_count;
      Stmt** body;
      int body_count;
      // Filled by resolve(); consumed by emit.
      LocalBinding binding; // function name in the enclosing scope
      LocalBinding callee;  // slot 0: closure / receiver
      LocalBinding param_bindings[UINT8_COUNT];
      int upvalue_count;
      struct {
        uint8_t index;
        bool is_local;
      } upvalues[UINT8_COUNT];
    } function;

    struct {
      Expr* condition;
      Stmt* then_branch;
      Stmt* else_branch; // may be nullptr
    } if_;

    struct {
      Expr* expression;
    } print;

    struct {
      Token keyword;
      Expr* value; // may be nullptr
    } return_;

    struct {
      Token name;
      Expr* initializer; // may be nullptr
      LocalBinding binding;
    } var;

    struct {
      Expr* condition;
      Stmt* body;
    } while_;
  } as;
};

typedef struct {
  Arena arena;
  Stmt** statements;
  int count;
  int capacity;
} AstProgram;

Expr* ast_new_expr(Arena* arena, ExprType type, int line);
Stmt* ast_new_stmt(Arena* arena, StmtType type, int line);
void ast_free_program(AstProgram* program);

#endif // CLOX_AST_H
