import Clox.Emit
import Clox.Syntax
import Clox.Resolve
import Clox.Chunk

/-!
# Compile pipeline

S0: `compileExpr` = surface expression emit.
S2: `compileProgram` = resolve then emit (Phase 4).
-/

namespace Clox.Compile

open Clox.Syntax Clox.Emit Clox.Resolve Clox.Chunk

/-- S0: compile an expression (no resolve). -/
def compileExpr := Emit.compile

/-- S2: resolve then emit. -/
def compileProgram (p : Program) : Except ResolveError Code :=
  match resolveProgram p with
  | .error e => .error e
  | .ok rp => .ok (emitProgram rp)

end Clox.Compile
