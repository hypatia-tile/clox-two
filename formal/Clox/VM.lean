import Clox.Chunk
import Clox.Value
import Clox.Eval

/-!
# VM — S0 expression machine

`run` executes a list of instructions on a value stack.
`none` means a runtime type/div error or stack underflow.
-/

namespace Clox.VM

open Clox.Value Clox.Chunk Clox.Eval

/-- One instruction step. -/
def step : Instr → List Value → Option (List Value)
  | .push v, s => some (v :: s)
  | .add, b :: a :: s => (evalBinOp .add a b).map (· :: s)
  | .sub, b :: a :: s => (evalBinOp .sub a b).map (· :: s)
  | .mul, b :: a :: s => (evalBinOp .mul a b).map (· :: s)
  | .div, b :: a :: s => (evalBinOp .div a b).map (· :: s)
  | .neg, a :: s => (evalUnOp .neg a).map (· :: s)
  | .not, a :: s => (evalUnOp .not a).map (· :: s)
  | .eq,  b :: a :: s => (evalBinOp .eq a b).map (· :: s)
  | .ne,  b :: a :: s => (evalBinOp .ne a b).map (· :: s)
  | .lt,  b :: a :: s => (evalBinOp .lt a b).map (· :: s)
  | .le,  b :: a :: s => (evalBinOp .le a b).map (· :: s)
  | .gt,  b :: a :: s => (evalBinOp .gt a b).map (· :: s)
  | .ge,  b :: a :: s => (evalBinOp .ge a b).map (· :: s)
  | _, _ => none

/-- Run a code list; returns the final stack. -/
def run : List Instr → List Value → Option (List Value)
  | [], s => some s
  | i :: is, s =>
      match step i s with
      | some s' => run is s'
      | none => none

end Clox.VM
