import Clox.Syntax
import Clox.Chunk
import Clox.Value

/-!
# Emit — S0 expression compiler

Translate pure S0 expressions to a postfix instruction list.
Variables / assignment are out of scope until later emit phases (`none`).
-/

namespace Clox.Emit

open Clox.Syntax Clox.Chunk Clox.Value

/-- Compile one expression to instructions (postfix). `none` = not S0. -/
def compile : Expr → Option (List Instr)
  | .literal v => some [.push v]
  | .var _ => none
  | .assign _ _ => none
  | .unary .neg e => (compile e).map (fun c => c ++ [.neg])
  | .unary .not e => (compile e).map (fun c => c ++ [.not])
  | .binary l .add r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.add]
  | .binary l .sub r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.sub]
  | .binary l .mul r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.mul]
  | .binary l .div r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.div]
  | .binary l .eq  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.eq]
  | .binary l .ne  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.ne]
  | .binary l .lt  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.lt]
  | .binary l .le  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.le]
  | .binary l .gt  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.gt]
  | .binary l .ge  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.ge]

end Clox.Emit
