import Clox.Emit
import Clox.Eval
import Clox.Syntax
import Clox.State
import Clox.VM
import Clox.Chunk
import Clox.Value

/-!
# Phase 1: expression compiler correctness

Functional form (for rewriting):
`run (compile e) s = (evalIn σ e).map (· :: s)`

Relational form (semantic statement):
`Eval σ e v → run (compile e) s = some (v :: s)`
-/

namespace Clox.Proofs.ExprCompile

open Clox.Value Clox.Syntax Clox.Chunk Clox.Eval Clox.VM Clox.Emit Clox.State

theorem run_append (p q : List Instr) (s : List Value) :
    run (p ++ q) s = (run p s).bind (run q) := by
  induction p generalizing s with
  | nil => simp [run]
  | cons i rest ih =>
      simp only [List.cons_append, run]
      cases step i s <;> simp [ih]

@[simp] theorem run_singleton (i : Instr) (s : List Value) :
    run [i] s = step i s := by
  simp [run]
  cases step i s <;> rfl

/-- Computational compiler correctness (any ambient state; S0 ignores env). -/
theorem compile_correct_evalIn (σ : State) (e : Expr) (s : List Value) :
    run (compile e) s = (evalIn σ e).map (fun v => v :: s) := by
  induction e generalizing s with
  | literal v =>
      simp [compile, evalIn, run, step]
  | unary op e ih =>
      cases op with
      | neg =>
          simp only [compile, evalIn]
          rw [run_append, ih]
          cases evalIn σ e <;> simp [run_singleton, step]
      | not =>
          simp only [compile, evalIn]
          rw [run_append, ih]
          cases evalIn σ e <;> simp [run_singleton, step]
  | binary l op r ihl ihr =>
      cases op with
      | add =>
          simp only [compile, evalIn]
          rw [run_append, run_append, ihl]
          cases evalIn σ l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases evalIn σ r <;> simp [run_singleton, step]
      | sub =>
          simp only [compile, evalIn]
          rw [run_append, run_append, ihl]
          cases evalIn σ l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases evalIn σ r <;> simp [run_singleton, step]
      | mul =>
          simp only [compile, evalIn]
          rw [run_append, run_append, ihl]
          cases evalIn σ l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases evalIn σ r <;> simp [run_singleton, step]
      | div =>
          simp only [compile, evalIn]
          rw [run_append, run_append, ihl]
          cases evalIn σ l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases evalIn σ r <;> simp [run_singleton, step]
      | eq =>
          simp only [compile, evalIn]
          rw [run_append, run_append, ihl]
          cases evalIn σ l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases evalIn σ r <;> simp [run_singleton, step]
      | ne =>
          simp only [compile, evalIn]
          rw [run_append, run_append, ihl]
          cases evalIn σ l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases evalIn σ r <;> simp [run_singleton, step]
      | lt =>
          simp only [compile, evalIn]
          rw [run_append, run_append, ihl]
          cases evalIn σ l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases evalIn σ r <;> simp [run_singleton, step]
      | le =>
          simp only [compile, evalIn]
          rw [run_append, run_append, ihl]
          cases evalIn σ l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases evalIn σ r <;> simp [run_singleton, step]
      | gt =>
          simp only [compile, evalIn]
          rw [run_append, run_append, ihl]
          cases evalIn σ l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases evalIn σ r <;> simp [run_singleton, step]
      | ge =>
          simp only [compile, evalIn]
          rw [run_append, run_append, ihl]
          cases evalIn σ l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases evalIn σ r <;> simp [run_singleton, step]

theorem compile_correct (e : Expr) (s : List Value) :
    run (compile e) s = (eval e).map (fun v => v :: s) := by
  simpa [eval] using compile_correct_evalIn .empty e s

theorem compile_correct_nil (e : Expr) :
    run (compile e) [] = (eval e).map fun v => [v] :=
  compile_correct e []

/-- Relational compiler correctness from the `Eval` judgment. -/
theorem compile_preserves_eval {σ : State} {e : Expr} {v : Value}
    (h : Eval σ e v) (s : List Value) :
    run (compile e) s = some (v :: s) := by
  have := compile_correct_evalIn σ e s
  rw [evalIn_complete h] at this
  simpa using this

/-- If evaluation is stuck, so is the compiled program. -/
theorem compile_preserves_stuck {σ : State} {e : Expr}
    (h : evalIn σ e = none) (s : List Value) :
    run (compile e) s = none := by
  simpa [h] using compile_correct_evalIn σ e s

end Clox.Proofs.ExprCompile
