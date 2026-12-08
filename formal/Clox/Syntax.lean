import Clox.Value

/-!
# Syntax — S0 expressions

Fragment of `src/ast.h` covering literals, unary/binary operators, and nesting
(grouping is just tree structure).
-/


namespace Clox.Syntax

open Clox.Value

/-- Unary operators in S0. -/
inductive UnOp where
  | neg   -- `-`
  | not   -- `!`
  deriving Repr, DecidableEq

/-- Binary operators in S0 (arithmetic + comparison + equality). -/
inductive BinOp where
  | add | sub | mul | div
  | eq | ne
  | lt | le | gt | ge
  deriving Repr, DecidableEq

/-- S0 expression AST. -/
inductive Expr where
  | literal : Value → Expr
  | unary   : UnOp → Expr → Expr
  | binary  : Expr → BinOp → Expr → Expr
  deriving Repr, DecidableEq

/-- `1 + 2` -/
def ex_add : Expr :=
  .binary (.literal (.num 1)) .add (.literal (.num 2))

/-- `3 * 4 - 1` -/
def ex_mul_sub : Expr :=
  .binary
    (.binary (.literal (.num 3)) .mul (.literal (.num 4)))
    .sub
    (.literal (.num 1))

/-- `(1 + 2) * 3` -/
def ex_group_mul : Expr :=
  .binary
    (.binary (.literal (.num 1)) .add (.literal (.num 2)))
    .mul
    (.literal (.num 3))

end Clox.Syntax
