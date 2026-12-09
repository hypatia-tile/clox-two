import Clox.Syntax
import Clox.Value
import Clox.State

/-!
# Evaluation semantics — expressions (S0–S2)

Primary meaning is the big-step judgment `Eval σ e v σ'` (`σ ⊢ e ⇓ v , σ'`).
Pure S0 expressions leave the state unchanged; `assign` threads an update.

`evalIn` is the executable oracle, proved equivalent to `Eval`.
-/

namespace Clox.Eval

open Clox.Value Clox.Syntax Clox.State

def isTruthy : Value → Bool
  | .nil => false
  | .bool b => b
  | .num _ => true
  | .str _ => true

def evalUnOp : UnOp → Value → Option Value
  | .neg, .num n => some (.num (-n))
  | .not, v => some (.bool (!(isTruthy v)))
  | .neg, _ => none

def evalBinOp : BinOp → Value → Value → Option Value
  | .add, .num a, .num b => some (.num (a + b))
  | .add, .str a, .str b => some (.str (a ++ b))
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

/-- Big-step evaluation: `σ ⊢ e ⇓ v ⊣ σ'`. -/
inductive Eval : State → Expr → Value → State → Prop where
  | literal {σ v} :
      Eval σ (.literal v) v σ
  | var {σ x v} :
      State.lookup σ x = some v →
      Eval σ (.var x) v σ
  | assign {σ σ' σ'' x e v} :
      Eval σ e v σ' →
      State.assign σ' x v = some σ'' →
      Eval σ (.assign x e) v σ''
  | unary {σ σ' op e a v} :
      Eval σ e a σ' →
      evalUnOp op a = some v →
      Eval σ (.unary op e) v σ'
  | binary {σ σ₁ σ₂ l op r a b v} :
      Eval σ l a σ₁ →
      Eval σ₁ r b σ₂ →
      evalBinOp op a b = some v →
      Eval σ (.binary l op r) v σ₂

/-- Executable oracle. -/
def evalIn : State → Expr → Option (Value × State)
  | σ, .literal v => some (v, σ)
  | σ, .var x => (State.lookup σ x).map fun v => (v, σ)
  | σ, .assign x e =>
      (evalIn σ e).bind fun (v, σ') =>
        (State.assign σ' x v).map fun σ'' => (v, σ'')
  | σ, .unary op e =>
      (evalIn σ e).bind fun (a, σ') =>
        (evalUnOp op a).map fun v => (v, σ')
  | σ, .binary l op r =>
      (evalIn σ l).bind fun (a, σ₁) =>
        (evalIn σ₁ r).bind fun (b, σ₂) =>
          (evalBinOp op a b).map fun v => (v, σ₂)

/-- Evaluate in the empty state; discard the final state. -/
def eval (e : Expr) : Option Value :=
  (evalIn .empty e).map (·.1)

theorem evalIn_sound {σ e v σ'} (h : evalIn σ e = some (v, σ')) :
    Eval σ e v σ' := by
  induction e generalizing σ v σ' with
  | literal w =>
      simp [evalIn] at h; obtain ⟨rfl, rfl⟩ := h; exact Eval.literal
  | var x =>
      simp only [evalIn] at h
      cases hl : State.lookup σ x with
      | none => simp [hl] at h
      | some w =>
          simp [hl] at h; obtain ⟨rfl, rfl⟩ := h
          exact Eval.var hl
  | assign x e ih =>
      simp only [evalIn] at h
      cases he : evalIn σ e with
      | none => simp [he] at h
      | some p =>
          obtain ⟨w, σ₁⟩ := p
          simp [he] at h
          cases ha : State.assign σ₁ x w with
          | none => simp [ha] at h
          | some σ₂ =>
              simp [ha] at h; obtain ⟨rfl, rfl⟩ := h
              exact Eval.assign (ih he) ha
  | unary op e ih =>
      simp only [evalIn] at h
      cases he : evalIn σ e with
      | none => simp [he] at h
      | some p =>
          obtain ⟨a, σ₁⟩ := p
          simp [he] at h
          cases ho : evalUnOp op a with
          | none => simp [ho] at h
          | some w =>
              simp [ho] at h; obtain ⟨rfl, rfl⟩ := h
              exact Eval.unary (ih he) ho
  | binary l op r ihl ihr =>
      simp only [evalIn] at h
      cases hl : evalIn σ l with
      | none => simp [hl] at h
      | some pl =>
          obtain ⟨a, σ₁⟩ := pl
          simp [hl] at h
          cases hr : evalIn σ₁ r with
          | none => simp [hr] at h
          | some pr =>
              obtain ⟨b, σ₂⟩ := pr
              simp [hr] at h
              cases ho : evalBinOp op a b with
              | none => simp [ho] at h
              | some w =>
                  simp [ho] at h; obtain ⟨rfl, rfl⟩ := h
                  exact Eval.binary (ihl hl) (ihr hr) ho

theorem evalIn_complete {σ e v σ'} (h : Eval σ e v σ') :
    evalIn σ e = some (v, σ') := by
  induction h with
  | literal => simp [evalIn]
  | var hl => simp [evalIn, hl]
  | assign _ ha ih => simp [evalIn, ih, ha]
  | unary _ ho ih => simp [evalIn, ih, ho]
  | binary _ _ ho ihL ihR => simp [evalIn, ihL, ihR, ho]

theorem evalIn_iff {σ e v σ'} :
    Eval σ e v σ' ↔ evalIn σ e = some (v, σ') :=
  ⟨evalIn_complete, evalIn_sound⟩

/-! ## Smoke-aligned S0 examples (`tests/smoke/arith.lox`) -/

theorem evalIn_ex_add :
    evalIn .empty Syntax.ex_add = some (.num 3, .empty) := by
  simp [evalIn, Syntax.ex_add, evalBinOp]

theorem evalIn_ex_mul_sub :
    evalIn .empty Syntax.ex_mul_sub = some (.num 11, .empty) := by
  simp [evalIn, Syntax.ex_mul_sub, evalBinOp]

theorem evalIn_ex_group_mul :
    evalIn .empty Syntax.ex_group_mul = some (.num 9, .empty) := by
  simp [evalIn, Syntax.ex_group_mul, evalBinOp]

example : Eval .empty Syntax.ex_add (.num 3) .empty :=
  evalIn_sound evalIn_ex_add

example : Eval .empty Syntax.ex_mul_sub (.num 11) .empty :=
  evalIn_sound evalIn_ex_mul_sub

example : Eval .empty Syntax.ex_group_mul (.num 9) .empty :=
  evalIn_sound evalIn_ex_group_mul

end Clox.Eval
