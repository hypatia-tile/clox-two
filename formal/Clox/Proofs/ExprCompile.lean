import Clox.Emit
import Clox.Eval
import Clox.Syntax
import Clox.State
import Clox.VM
import Clox.Chunk
import Clox.Value

/-!
# Phase 1: expression compiler correctness (S0)

When `compile e = some code`:

`run code s = (evalIn σ e).map fun (v, _) => v :: s`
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

private theorem run_after_left
    {σ : State} {l r : Expr} {op : BinOp} {iop : Instr}
    {cl cr : List Instr} {s : List Value}
    (ihl : run cl s = (evalIn σ l).map fun p => p.1 :: s)
    (ihr : ∀ (σ' : State) (s' : List Value),
      run cr s' = (evalIn σ' r).map fun p => p.1 :: s')
    (hstep : ∀ (a b : Value) (s' : List Value),
      step iop (b :: a :: s') = (evalBinOp op a b).map (· :: s')) :
    run (cl ++ (cr ++ [iop])) s =
      (evalIn σ (.binary l op r)).map fun p => p.1 :: s := by
  simp only [evalIn]
  rw [run_append, ihl]
  cases evalIn σ l with
  | none => simp
  | some p =>
      simp
      rw [run_append, ihr p.2 (p.1 :: s)]
      cases evalIn p.2 r with
      | none => simp
      | some q =>
          cases hb : evalBinOp op p.1 q.1 with
          | none => simp [run_singleton, hstep, hb]
          | some v => simp [run_singleton, hstep, hb]

private theorem binop_case
    (σ : State) (l r : Expr) (op : BinOp) (iop : Instr)
    (cl cr code : List Instr) (s : List Value)
    (hcode : code = cl ++ (cr ++ [iop]))
    (hl : compile l = some cl) (hr : compile r = some cr)
    (ihl : ∀ σ code s, compile l = some code →
      run code s = (evalIn σ l).map fun p => p.1 :: s)
    (ihr : ∀ σ code s, compile r = some code →
      run code s = (evalIn σ r).map fun p => p.1 :: s)
    (hstep : ∀ a b s', step iop (b :: a :: s') = (evalBinOp op a b).map (· :: s')) :
    run code s = (evalIn σ (.binary l op r)).map fun p => p.1 :: s := by
  subst hcode
  exact run_after_left (ihl σ cl s hl) (fun σ' s' => ihr σ' cr s' hr) hstep

/-- Computational compiler correctness when `compile` succeeds. -/
theorem compile_correct_evalIn (σ : State) (e : Expr) (code : List Instr)
    (s : List Value) (hc : compile e = some code) :
    run code s = (evalIn σ e).map fun p => p.1 :: s := by
  induction e generalizing σ code s with
  | literal v =>
      simp [compile] at hc; subst hc
      simp [evalIn, run, step]
  | var x =>
      simp [compile] at hc
  | assign x e _ =>
      simp [compile] at hc
  | unary op e ih =>
      cases op with
      | neg =>
          simp only [compile] at hc
          cases hec : compile e with
          | none => simp [hec] at hc
          | some ce =>
              simp [hec] at hc; subst hc
              simp only [evalIn]
              rw [run_append, ih σ ce s hec]
              cases he : evalIn σ e with
              | none => simp
              | some p =>
                  cases hu : evalUnOp UnOp.neg p.1 with
                  | none => simp [he, hu, run_singleton, step]
                  | some v => simp [he, hu, run_singleton, step]
      | not =>
          simp only [compile] at hc
          cases hec : compile e with
          | none => simp [hec] at hc
          | some ce =>
              simp [hec] at hc; subst hc
              simp only [evalIn]
              rw [run_append, ih σ ce s hec]
              cases he : evalIn σ e with
              | none => simp
              | some p =>
                  cases hu : evalUnOp UnOp.not p.1 with
                  | none => simp [he, hu, run_singleton, step]
                  | some v => simp [he, hu, run_singleton, step]
  | binary l op r ihl ihr =>
      cases op with
      | add =>
          simp only [compile] at hc
          cases hl : compile l with
          | none => simp [hl] at hc
          | some cl =>
              simp [hl] at hc
              cases hr : compile r with
              | none => simp [hr] at hc
              | some cr =>
                  simp [hr] at hc
                  exact binop_case σ l r .add .add cl cr code s hc.symm hl hr ihl ihr
                    (fun a b s' => by simp [step])
      | sub =>
          simp only [compile] at hc
          cases hl : compile l with
          | none => simp [hl] at hc
          | some cl =>
              simp [hl] at hc
              cases hr : compile r with
              | none => simp [hr] at hc
              | some cr =>
                  simp [hr] at hc
                  exact binop_case σ l r .sub .sub cl cr code s hc.symm hl hr ihl ihr
                    (fun a b s' => by simp [step])
      | mul =>
          simp only [compile] at hc
          cases hl : compile l with
          | none => simp [hl] at hc
          | some cl =>
              simp [hl] at hc
              cases hr : compile r with
              | none => simp [hr] at hc
              | some cr =>
                  simp [hr] at hc
                  exact binop_case σ l r .mul .mul cl cr code s hc.symm hl hr ihl ihr
                    (fun a b s' => by simp [step])
      | div =>
          simp only [compile] at hc
          cases hl : compile l with
          | none => simp [hl] at hc
          | some cl =>
              simp [hl] at hc
              cases hr : compile r with
              | none => simp [hr] at hc
              | some cr =>
                  simp [hr] at hc
                  exact binop_case σ l r .div .div cl cr code s hc.symm hl hr ihl ihr
                    (fun a b s' => by simp [step])
      | eq =>
          simp only [compile] at hc
          cases hl : compile l with
          | none => simp [hl] at hc
          | some cl =>
              simp [hl] at hc
              cases hr : compile r with
              | none => simp [hr] at hc
              | some cr =>
                  simp [hr] at hc
                  exact binop_case σ l r .eq .eq cl cr code s hc.symm hl hr ihl ihr
                    (fun a b s' => by simp [step])
      | ne =>
          simp only [compile] at hc
          cases hl : compile l with
          | none => simp [hl] at hc
          | some cl =>
              simp [hl] at hc
              cases hr : compile r with
              | none => simp [hr] at hc
              | some cr =>
                  simp [hr] at hc
                  exact binop_case σ l r .ne .ne cl cr code s hc.symm hl hr ihl ihr
                    (fun a b s' => by simp [step])
      | lt =>
          simp only [compile] at hc
          cases hl : compile l with
          | none => simp [hl] at hc
          | some cl =>
              simp [hl] at hc
              cases hr : compile r with
              | none => simp [hr] at hc
              | some cr =>
                  simp [hr] at hc
                  exact binop_case σ l r .lt .lt cl cr code s hc.symm hl hr ihl ihr
                    (fun a b s' => by simp [step])
      | le =>
          simp only [compile] at hc
          cases hl : compile l with
          | none => simp [hl] at hc
          | some cl =>
              simp [hl] at hc
              cases hr : compile r with
              | none => simp [hr] at hc
              | some cr =>
                  simp [hr] at hc
                  exact binop_case σ l r .le .le cl cr code s hc.symm hl hr ihl ihr
                    (fun a b s' => by simp [step])
      | gt =>
          simp only [compile] at hc
          cases hl : compile l with
          | none => simp [hl] at hc
          | some cl =>
              simp [hl] at hc
              cases hr : compile r with
              | none => simp [hr] at hc
              | some cr =>
                  simp [hr] at hc
                  exact binop_case σ l r .gt .gt cl cr code s hc.symm hl hr ihl ihr
                    (fun a b s' => by simp [step])
      | ge =>
          simp only [compile] at hc
          cases hl : compile l with
          | none => simp [hl] at hc
          | some cl =>
              simp [hl] at hc
              cases hr : compile r with
              | none => simp [hr] at hc
              | some cr =>
                  simp [hr] at hc
                  exact binop_case σ l r .ge .ge cl cr code s hc.symm hl hr ihl ihr
                    (fun a b s' => by simp [step])

theorem compile_correct (e : Expr) (code : List Instr) (s : List Value)
    (hc : compile e = some code) :
    run code s = (eval e).map (fun v => v :: s) := by
  have h := compile_correct_evalIn .empty e code s hc
  simp [eval] at h ⊢
  cases he : evalIn State.empty e with
  | none => simp [he] at h ⊢; exact h
  | some p => simp [he] at h ⊢; exact h

theorem compile_correct_nil (e : Expr) (code : List Instr)
    (hc : compile e = some code) :
    run code [] = (eval e).map fun v => [v] :=
  compile_correct e code [] hc

theorem compile_preserves_eval {σ : State} {e : Expr} {v : Value} {σ' : State}
    {code : List Instr}
    (hc : compile e = some code) (h : Eval σ e v σ') (s : List Value) :
    run code s = some (v :: s) := by
  have := compile_correct_evalIn σ e code s hc
  rw [evalIn_complete h] at this
  simpa using this

end Clox.Proofs.ExprCompile
