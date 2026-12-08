import Clox.Value

/-!
# Bytecode — S0 expression instructions

Tiny opcode set sufficient for S0 expression compilation. Broader clox opcodes
arrive in Phase 4. Comparison ops are first-class here (the C compiler expands
some of them; the math model keeps them direct for clearer proofs).
-/

namespace Clox.Chunk

open Clox.Value

/-- Stack instructions for S0 expressions. -/
inductive Instr where
  | push (v : Value)
  | add | sub | mul | div
  | neg | not
  | eq | ne | lt | le | gt | ge
  deriving Repr, DecidableEq

end Clox.Chunk
