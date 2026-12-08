import Clox.Value

/-!
# Syntax — S0–S2 fragment

Expressions: S0 ops + variables + assignment.
Statements: `print`, `var`, expression statements, blocks.
-/

namespace Clox.Syntax

open Clox.Value

inductive UnOp where
  | neg
  | not
  deriving Repr, DecidableEq

inductive BinOp where
  | add | sub | mul | div
  | eq | ne
  | lt | le | gt | ge
  deriving Repr, DecidableEq

/-- Expressions through S2 (no calls). -/
inductive Expr where
  | literal : Value → Expr
  | var     : String → Expr
  | assign  : String → Expr → Expr
  | unary   : UnOp → Expr → Expr
  | binary  : Expr → BinOp → Expr → Expr
  deriving Repr, DecidableEq

/-- Statements through S2. -/
inductive Stmt where
  | expr   : Expr → Stmt
  | print  : Expr → Stmt
  | varDecl : String → Expr → Stmt
  | block  : List Stmt → Stmt
  deriving Repr
  -- `DecidableEq` omitted: nested `List Stmt` needs a hand-written instance.

abbrev Program := List Stmt

/-! ## S0 arithmetic smoke (`tests/smoke/arith.lox`) -/

def ex_add : Expr :=
  .binary (.literal (.num 1)) .add (.literal (.num 2))

def ex_mul_sub : Expr :=
  .binary
    (.binary (.literal (.num 3)) .mul (.literal (.num 4)))
    .sub
    (.literal (.num 1))

def ex_group_mul : Expr :=
  .binary
    (.binary (.literal (.num 1)) .add (.literal (.num 2)))
    .mul
    (.literal (.num 3))

/-! ## S2 vars smoke (`tests/smoke/vars.lox`) -/

/--
```
var a = "hi";
print a;
{
  var b = a + "!";
  print b;
}
```
-/
def prog_vars : Program :=
  [ .varDecl "a" (.literal (.str "hi"))
  , .print (.var "a")
  , .block
      [ .varDecl "b" (.binary (.var "a") .add (.literal (.str "!")))
      , .print (.var "b")
      ]
  ]

end Clox.Syntax
