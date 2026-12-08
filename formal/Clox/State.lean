import Clox.Value

/-!
# Machine state

Big-step judgments carry an explicit `State`. Environments are scoped frames
(innermost at the head of `scopes`) so blocks push/pop without a resolve pass.
-/

namespace Clox.State

open Clox.Value

/-- Name → value bindings in one scope (association list; first match wins). -/
abbrev Env := List (String × Value)

/-- Evaluation / execution state. -/
structure State where
  /-- Scope stack; head is the innermost frame. Always non-empty in well-formed
  execution (global frame). -/
  scopes : List Env := [[]]
  deriving Repr, DecidableEq, Inhabited

namespace State

def empty : State := { scopes := [[]] }

/-- Look up `x` from innermost scope outward. -/
def lookup : State → String → Option Value
  | ⟨[]⟩, _ => none
  | ⟨env :: rest⟩, x =>
      match env.find? (fun p => p.1 = x) with
      | some (_, v) => some v
      | none => lookup ⟨rest⟩ x

/-- Declare / shadow `x` in the innermost scope. -/
def declare : State → String → Value → State
  | ⟨[]⟩, x, v => ⟨[[(x, v)]]⟩
  | ⟨env :: rest⟩, x, v => ⟨((x, v) :: env) :: rest⟩

/-- Update the first binding of `x` inside one env frame. -/
def updateEnv : Env → String → Value → Option Env
  | [], _, _ => none
  | (y, w) :: rest, x, v =>
      if y = x then some ((x, v) :: rest)
      else (updateEnv rest x v).map fun rest' => (y, w) :: rest'

/-- Assign to an existing binding (nearest scope). `none` if unbound. -/
def assign : State → String → Value → Option State
  | ⟨[]⟩, _, _ => none
  | ⟨env :: rest⟩, x, v =>
      match updateEnv env x v with
      | some env' => some ⟨env' :: rest⟩
      | none =>
          match assign ⟨rest⟩ x v with
          | some ⟨rest'⟩ => some ⟨env :: rest'⟩
          | none => none

def pushScope (σ : State) : State :=
  { σ with scopes := [] :: σ.scopes }

def popScope : State → Option State
  | ⟨_ :: rest⟩ => some ⟨rest⟩
  | ⟨[]⟩ => none

end State

/-- Print observation trace. -/
abbrev Trace := List Value

end Clox.State
