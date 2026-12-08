import Clox.Syntax
import Clox.Value

/-!
# Evaluation semantics — S0 expressions

Big-step evaluation into `Option Value` (type errors and div-by-zero are `none`).
-/


namespace Clox.Eval

open Clox.Value Clox.Syntax

/-- Apply a unary operator. -/
def evalUnOp : UnOp → Value → Option Value
  | .neg, .num n => some (.num (-n))
  | .not, v =>
      -- Lox: only `nil` and `false` are falsey.
      let truthy :=
        match v with
        | .nil => false
        | .bool b => b
        | .num _ => true
      some (.bool (!truthy))
  | .neg, _ => none

/-- Apply a binary operator. -/
def evalBinOp : BinOp → Value → Value → Option Value
  | .add, .num a, .num b => some (.num (a + b))
  | .sub, .num a, .num b => some (.num (a - b))
  | .mul, .num a, .num b => some (.num (a * b))
  | .div, .num a, .num b =>
      if b = 0 then none else some (.num (a / b))
  | .eq,  a, b => some (.bool (a == b))
  | .ne,  a, b => some (.bool (a != b))
  | .lt,  .num a, .num b => some (.bool (a < b))
  | .le,  .num a, .num b => some (.bool (a ≤ b))
  | .gt,  .num a, .num b => some (.bool (a > b))
  | .ge,  .num a, .num b => some (.bool (a ≥ b))
  | _, _, _ => none

/-- Big-step evaluation of an S0 expression. -/
def eval : Expr → Option Value
  | .literal v => some v
  | .unary op e => (eval e).bind (evalUnOp op)
  | .binary l op r =>
      (eval l).bind fun a => (eval r).bind fun b => evalBinOp op a b

/-! ## Smoke-aligned examples (`tests/smoke/arith.lox`) -/

example : eval Syntax.ex_add = some (.num 3) := by native_decide
example : eval Syntax.ex_mul_sub = some (.num 11) := by native_decide
example : eval Syntax.ex_group_mul = some (.num 9) := by native_decide

end Clox.Eval
