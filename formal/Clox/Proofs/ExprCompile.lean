import Clox.Emit
import Clox.Eval
import Clox.Syntax
import Clox.VM
import Clox.Chunk
import Clox.Value

/-!
# Phase 1: expression compiler correctness

`run (compile e) s = (eval e).map (· :: s)`
-/

namespace Clox.Proofs.ExprCompile

open Clox.Value Clox.Syntax Clox.Chunk Clox.Eval Clox.VM Clox.Emit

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

theorem compile_correct (e : Expr) (s : List Value) :
    run (compile e) s = (eval e).map (fun v => v :: s) := by
  induction e generalizing s with
  | literal v =>
      simp [compile, eval, run, step]
  | unary op e ih =>
      cases op with
      | neg =>
          simp only [compile, eval]
          rw [run_append, ih]
          cases eval e <;> simp [run_singleton, step]
      | not =>
          simp only [compile, eval]
          rw [run_append, ih]
          cases eval e <;> simp [run_singleton, step]
  | binary l op r ihl ihr =>
      -- `compile` builds `(compile l ++ compile r) ++ [opInstr]`.
      cases op with
      | add =>
          simp only [compile, eval]
          rw [run_append, run_append, ihl]
          cases eval l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases eval r <;> simp [run_singleton, step]
      | sub =>
          simp only [compile, eval]
          rw [run_append, run_append, ihl]
          cases eval l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases eval r <;> simp [run_singleton, step]
      | mul =>
          simp only [compile, eval]
          rw [run_append, run_append, ihl]
          cases eval l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases eval r <;> simp [run_singleton, step]
      | div =>
          simp only [compile, eval]
          rw [run_append, run_append, ihl]
          cases eval l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases eval r <;> simp [run_singleton, step]
      | eq =>
          simp only [compile, eval]
          rw [run_append, run_append, ihl]
          cases eval l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases eval r <;> simp [run_singleton, step]
      | ne =>
          simp only [compile, eval]
          rw [run_append, run_append, ihl]
          cases eval l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases eval r <;> simp [run_singleton, step]
      | lt =>
          simp only [compile, eval]
          rw [run_append, run_append, ihl]
          cases eval l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases eval r <;> simp [run_singleton, step]
      | le =>
          simp only [compile, eval]
          rw [run_append, run_append, ihl]
          cases eval l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases eval r <;> simp [run_singleton, step]
      | gt =>
          simp only [compile, eval]
          rw [run_append, run_append, ihl]
          cases eval l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases eval r <;> simp [run_singleton, step]
      | ge =>
          simp only [compile, eval]
          rw [run_append, run_append, ihl]
          cases eval l with
          | none => simp
          | some a =>
              simp
              rw [ihr]
              cases eval r <;> simp [run_singleton, step]

theorem compile_correct_nil (e : Expr) :
    run (compile e) [] = (eval e).map fun v => [v] :=
  compile_correct e []

end Clox.Proofs.ExprCompile
