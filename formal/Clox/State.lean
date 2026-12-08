import Clox.Value

/-!
# Machine state

Big-step judgments carry an explicit `State` (environment now; heap/frames later).
S0 expressions are pure readers of `State`; statements will thread it.
-/

namespace Clox.State

open Clox.Value

/-- Name → value environment (association list; first match wins). -/
abbrev Env := List (String × Value)

/-- Evaluation / execution state. -/
structure State where
  env : Env := []
  deriving Repr, DecidableEq, Inhabited

namespace State

def empty : State := {}

def lookup (σ : State) (x : String) : Option Value :=
  match σ.env.find? (fun p => p.1 = x) with
  | some (_, v) => some v
  | none => none

def bind (σ : State) (x : String) (v : Value) : State :=
  { σ with env := (x, v) :: σ.env }

end State

end Clox.State
