import Clox.Chunk
import Clox.Value
import Clox.Eval
import Clox.State

/-!
# VM — S0 expression machine + S2 slots/globals/print

`run` executes a code list on an expression stack (Phase 1).
`runCode` executes with slots, globals, and a print trace (Phase 4).
-/

namespace Clox.VM

open Clox.Value Clox.Chunk Clox.Eval Clox.State

/-- One instruction step on a value stack (S0). -/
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

/-- Run a code list; returns the final stack (S0). -/
def run : List Instr → List Value → Option (List Value)
  | [], s => some s
  | i :: is, s =>
      match step i s with
      | some s' => run is s'
      | none => none

/-- Full VM configuration for S2 programs. -/
structure Config where
  stack : List Value := []
  /-- Local slots; index 0 reserved. -/
  slots : List Value := [.nil]
  globals : List (String × Value) := []
  trace : Trace := []
  deriving Repr, DecidableEq, Inhabited

def Config.empty : Config := {}

/-- Read slot `i`, treating missing entries as absent. -/
def getSlot : List Value → Nat → Option Value
  | [], _ => none
  | v :: _, 0 => some v
  | _ :: rest, n + 1 => getSlot rest n

/-- Write slot `i`, padding with `nil` if the list is short. -/
def setSlot : List Value → Nat → Value → List Value
  | [], 0, v => [v]
  | [], n + 1, v => .nil :: setSlot [] n v
  | _ :: rest, 0, v => v :: rest
  | x :: rest, n + 1, v => x :: setSlot rest n v

def getGlobal (globals : List (String × Value)) (name : String) : Option Value :=
  let rec go : List (String × Value) → Option Value
    | [] => none
    | (n, w) :: rest => if n == name then some w else go rest
  go globals

def setGlobal (globals : List (String × Value)) (name : String) (v : Value) :
    List (String × Value) :=
  let rec go : List (String × Value) → List (String × Value)
    | [] => [(name, v)]
    | (n, w) :: rest =>
        if n == name then (name, v) :: rest else (n, w) :: go rest
  go globals

/-- One instruction step on a full config. -/
def stepCfg : Instr → Config → Option Config
  | .push v, c => some { c with stack := v :: c.stack }
  | .add, c =>
      match c.stack with
      | b :: a :: s =>
          (evalBinOp .add a b).map fun v => { c with stack := v :: s }
      | _ => none
  | .sub, c =>
      match c.stack with
      | b :: a :: s =>
          (evalBinOp .sub a b).map fun v => { c with stack := v :: s }
      | _ => none
  | .mul, c =>
      match c.stack with
      | b :: a :: s =>
          (evalBinOp .mul a b).map fun v => { c with stack := v :: s }
      | _ => none
  | .div, c =>
      match c.stack with
      | b :: a :: s =>
          (evalBinOp .div a b).map fun v => { c with stack := v :: s }
      | _ => none
  | .neg, c =>
      match c.stack with
      | a :: s => (evalUnOp .neg a).map fun v => { c with stack := v :: s }
      | _ => none
  | .not, c =>
      match c.stack with
      | a :: s => (evalUnOp .not a).map fun v => { c with stack := v :: s }
      | _ => none
  | .eq, c =>
      match c.stack with
      | b :: a :: s =>
          (evalBinOp .eq a b).map fun v => { c with stack := v :: s }
      | _ => none
  | .ne, c =>
      match c.stack with
      | b :: a :: s =>
          (evalBinOp .ne a b).map fun v => { c with stack := v :: s }
      | _ => none
  | .lt, c =>
      match c.stack with
      | b :: a :: s =>
          (evalBinOp .lt a b).map fun v => { c with stack := v :: s }
      | _ => none
  | .le, c =>
      match c.stack with
      | b :: a :: s =>
          (evalBinOp .le a b).map fun v => { c with stack := v :: s }
      | _ => none
  | .gt, c =>
      match c.stack with
      | b :: a :: s =>
          (evalBinOp .gt a b).map fun v => { c with stack := v :: s }
      | _ => none
  | .ge, c =>
      match c.stack with
      | b :: a :: s =>
          (evalBinOp .ge a b).map fun v => { c with stack := v :: s }
      | _ => none
  | .getLocal i, c =>
      match getSlot c.slots i with
      | some v => some { c with stack := v :: c.stack }
      | none => none
  | .setLocal i, c =>
      match c.stack with
      | v :: _ => some { c with slots := setSlot c.slots i v }
      | [] => none
  | .getGlobal name, c =>
      match getGlobal c.globals name with
      | some v => some { c with stack := v :: c.stack }
      | none => none
  | .setGlobal name, c =>
      match c.stack with
      | v :: _ => some { c with globals := setGlobal c.globals name v }
      | [] => none
  | .defineGlobal name, c =>
      match c.stack with
      | v :: s =>
          some { c with stack := s, globals := setGlobal c.globals name v }
      | [] => none
  | .print, c =>
      match c.stack with
      | v :: s => some { c with stack := s, trace := c.trace ++ [v] }
      | [] => none
  | .pop, c =>
      match c.stack with
      | _ :: s => some { c with stack := s }
      | [] => none

/-- Run code on a config; returns the final config. -/
def runCfg : Code → Config → Option Config
  | [], c => some c
  | i :: is, c =>
      match stepCfg i c with
      | some c' => runCfg is c'
      | none => none

/-- Run code from an empty config; observation is the print trace. -/
def runCode (code : Code) : Option Trace :=
  (runCfg code .empty).map (·.trace)

end Clox.VM
