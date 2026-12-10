import Clox.Value

/-!
# Bytecode — S0–S2 instructions

Idealized opcodes for expression ops plus globals/locals/print (Phase 4).
Comparison ops are first-class (C expands some of them).
-/

namespace Clox.Chunk

open Clox.Value

/-- Stack / slot / global instructions. -/
inductive Instr where
  | push (v : Value)
  | add | sub | mul | div
  | neg | not
  | eq | ne | lt | le | gt | ge
  | getLocal (slot : Nat)
  | setLocal (slot : Nat)      -- keeps the value on the stack
  | getGlobal (name : String)
  | setGlobal (name : String)  -- keeps the value on the stack
  | defineGlobal (name : String)  -- pops into the global table
  | print                     -- pops into the observation trace
  | pop
  deriving Repr, DecidableEq

abbrev Code := List Instr

end Clox.Chunk
