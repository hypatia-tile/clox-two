import Clox.Emit
import Clox.Syntax

/-!
# Compile pipeline (S0)

For Phase 1, compile is just expression emit (no resolve yet).
-/


namespace Clox.Compile

open Clox.Syntax Clox.Emit

/-- S0: compile an expression (resolve is identity until Phase 3). -/
def compileExpr := Emit.compile

end Clox.Compile
