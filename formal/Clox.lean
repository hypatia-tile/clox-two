import Clox.Syntax
import Clox.Value
import Clox.State
import Clox.Eval
import Clox.Exec
import Clox.Resolve
import Clox.Chunk
import Clox.VM
import Clox.Emit
import Clox.Compile
import Clox.Proofs
import Clox.Conformance

/-!
# Clox

Lean 4 model of clox-two semantics. See `docs/formal/PLAN.md`.

Phase 3: S2 resolve pass (`Binding` annotations) + erasure theorem.
-/
