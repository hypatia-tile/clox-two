import Clox.Proofs.ExprCompile
import Clox.Proofs.Resolve

/-!
# Proofs

Phase 1: expression compiler correctness.
Phase 2: statement execution oracles.
Phase 3: resolve erasure (`erase ∘ resolve = id` on success).
-/

namespace Clox.Proofs

def phase : String := "3-resolve"

end Clox.Proofs
