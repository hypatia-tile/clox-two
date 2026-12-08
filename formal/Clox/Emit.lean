import Clox.Syntax
import Clox.Chunk
import Clox.Value

/-!
# Emit — S0 expression compiler

Translate `Expr` to a postfix instruction list.
-/

namespace Clox.Emit

open Clox.Syntax Clox.Chunk Clox.Value

/-- Compile one expression to instructions (postfix). -/
def compile : Expr → List Instr
  | .literal v => [.push v]
  | .unary .neg e => compile e ++ [.neg]
  | .unary .not e => compile e ++ [.not]
  | .binary l .add r => compile l ++ compile r ++ [.add]
  | .binary l .sub r => compile l ++ compile r ++ [.sub]
  | .binary l .mul r => compile l ++ compile r ++ [.mul]
  | .binary l .div r => compile l ++ compile r ++ [.div]
  | .binary l .eq  r => compile l ++ compile r ++ [.eq]
  | .binary l .ne  r => compile l ++ compile r ++ [.ne]
  | .binary l .lt  r => compile l ++ compile r ++ [.lt]
  | .binary l .le  r => compile l ++ compile r ++ [.le]
  | .binary l .gt  r => compile l ++ compile r ++ [.gt]
  | .binary l .ge  r => compile l ++ compile r ++ [.ge]

end Clox.Emit
