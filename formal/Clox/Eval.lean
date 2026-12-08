import Clox.Syntax
import Clox.Value
import Clox.State

/-!
# Evaluation semantics — S0 expressions

Primary meaning is the big-step judgment `Eval σ e v` (`σ ⊢ e ⇓ v`), a `Prop`
that includes the ambient `State`. S0 expressions do not mutate `σ`; later
phases extend this with state-threading statement judgments.

The total function `evalIn` is the executable oracle (for `#eval` / fixtures);
it is proved equivalent to `Eval`.
-/

namespace Clox.Eval

open Clox.Value Clox.Syntax Clox.State

/-- Lox truthiness: only `nil` and `false` are falsey. -/
def isTruthy : Value → Bool
  | .nil => false
  | .bool b => b
  | .num _ => true

/-- Apply a unary operator (shared by eval oracle and VM). -/
def evalUnOp : UnOp → Value → Option Value
  | .neg, .num n => some (.num (-n))
  | .not, v => some (.bool (!(isTruthy v)))
  | .neg, _ => none

/-- Apply a binary operator (shared by eval oracle and VM). -/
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

/-- Big-step evaluation judgment: `σ ⊢ e ⇓ v`. -/
inductive Eval : State → Expr → Value → Prop where
  | literal {σ v} :
      Eval σ (.literal v) v
  | unary {σ op e a v} :
      Eval σ e a →
      evalUnOp op a = some v →
      Eval σ (.unary op e) v
  | binary {σ l op r a b v} :
      Eval σ l a →
      Eval σ r b →
      evalBinOp op a b = some v →
      Eval σ (.binary l op r) v

/-- Executable oracle under an ambient state (S0 ignores `env`). -/
def evalIn : State → Expr → Option Value
  | _, .literal v => some v
  | σ, .unary op e => (evalIn σ e).bind (evalUnOp op)
  | σ, .binary l op r =>
      (evalIn σ l).bind fun a => (evalIn σ r).bind fun b => evalBinOp op a b

/-- Convenience: evaluate in the empty state. -/
def eval (e : Expr) : Option Value := evalIn .empty e

theorem evalIn_sound {σ e v} (h : evalIn σ e = some v) : Eval σ e v := by
  induction e generalizing v with
  | literal w =>
      simp [evalIn] at h; subst h; exact Eval.literal
  | unary op e ih =>
      simp only [evalIn] at h
      cases he : evalIn σ e with
      | none => simp [he] at h
      | some a =>
          simp [he] at h
          exact Eval.unary (ih he) h
  | binary l op r ihl ihr =>
      simp only [evalIn] at h
      cases hl : evalIn σ l with
      | none => simp [hl] at h
      | some a =>
          simp [hl] at h
          cases hr : evalIn σ r with
          | none => simp [hr] at h
          | some b =>
              simp [hr] at h
              exact Eval.binary (ihl hl) (ihr hr) h

theorem evalIn_complete {σ e v} (h : Eval σ e v) : evalIn σ e = some v := by
  induction h with
  | literal => simp [evalIn]
  | unary _ hOp ih =>
      simp [evalIn, ih, hOp]
  | binary _ _ hOp ihL ihR =>
      simp [evalIn, ihL, ihR, hOp]

theorem evalIn_iff {σ e v} : Eval σ e v ↔ evalIn σ e = some v :=
  ⟨evalIn_complete, evalIn_sound⟩

theorem eval_iff {e v} : Eval .empty e v ↔ eval e = some v := by
  simpa [eval] using (evalIn_iff (σ := .empty) (e := e) (v := v))

/-! ## Smoke-aligned examples (`tests/smoke/arith.lox`) -/

example : Eval .empty Syntax.ex_add (.num 3) :=
  evalIn_sound (by native_decide : evalIn .empty Syntax.ex_add = some (.num 3))

example : Eval .empty Syntax.ex_mul_sub (.num 11) :=
  evalIn_sound (by native_decide : evalIn .empty Syntax.ex_mul_sub = some (.num 11))

example : Eval .empty Syntax.ex_group_mul (.num 9) :=
  evalIn_sound (by native_decide : evalIn .empty Syntax.ex_group_mul = some (.num 9))

end Clox.Eval
