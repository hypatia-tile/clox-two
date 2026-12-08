import Clox.Eval
import Clox.Syntax
import Clox.State
import Clox.Value

/-!
# Execution semantics — statements (S1–S2)

Primary meaning: inductive Prop `Exec` / `Execs` (state-threading, print traces).
`execIn` / `execsIn` are the executable oracles used by conformance fixtures.

Equivalence proofs `Exec ↔ execIn` are deferred (mutual induction on statements);
fixtures check the oracle directly, matching Phase 2 exit criteria.
-/

namespace Clox.Exec

open Clox.Value Clox.Syntax Clox.State Clox.Eval

mutual
/-- Big-step execution of one statement. -/
inductive Exec : State → Stmt → State → Trace → Prop where
  | expr {σ σ' e v} :
      Eval σ e v σ' →
      Exec σ (.expr e) σ' []
  | print {σ σ' e v} :
      Eval σ e v σ' →
      Exec σ (.print e) σ' [v]
  | varDecl {σ σ' x e v} :
      Eval σ e v σ' →
      Exec σ (.varDecl x e) (State.declare σ' x v) []
  | block {σ σ₁ σ₂ body t} :
      Execs (State.pushScope σ) body σ₁ t →
      State.popScope σ₁ = some σ₂ →
      Exec σ (.block body) σ₂ t

/-- Big-step execution of a statement list (sequencing concatenates traces). -/
inductive Execs : State → List Stmt → State → Trace → Prop where
  | nil {σ} :
      Execs σ [] σ []
  | cons {σ σ₁ σ₂ s rest t₁ t₂} :
      Exec σ s σ₁ t₁ →
      Execs σ₁ rest σ₂ t₂ →
      Execs σ (s :: rest) σ₂ (t₁ ++ t₂)
end

mutual
/-- Executable oracle for one statement. -/
def execIn : State → Stmt → Option (State × Trace)
  | σ, .expr e =>
      (evalIn σ e).map fun (_, σ') => (σ', [])
  | σ, .print e =>
      (evalIn σ e).map fun (v, σ') => (σ', [v])
  | σ, .varDecl x e =>
      (evalIn σ e).map fun (v, σ') => (State.declare σ' x v, [])
  | σ, .block body =>
      (execsIn (State.pushScope σ) body).bind fun (σ₁, t) =>
        (State.popScope σ₁).map fun σ₂ => (σ₂, t)

/-- Executable oracle for a statement list. -/
def execsIn : State → List Stmt → Option (State × Trace)
  | σ, [] => some (σ, [])
  | σ, s :: rest =>
      (execIn σ s).bind fun (σ₁, t₁) =>
        (execsIn σ₁ rest).map fun (σ₂, t₂) => (σ₂, t₁ ++ t₂)
end

/-- Run a whole program from the empty state. -/
def runProgram (p : Program) : Option Trace :=
  (execsIn .empty p).map (·.2)

end Clox.Exec
