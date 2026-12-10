import Clox.Proofs.ExprCompile
import Clox.Proofs.Resolve
import Clox.Proofs.Preserve

/-!
# Proofs

Phase 1: expression compiler correctness.
Phase 2: statement execution oracles.
Phase 3: resolve erasure (`eraseExpr` on success).
Phase 4: resolve→emit→VM preserves Exec traces (S2 fixtures).
-/

namespace Clox.Proofs

def phase : String := "4-preserve"

end Clox.Proofs
