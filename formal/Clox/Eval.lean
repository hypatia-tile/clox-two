/-!
# Evaluation semantics

Reference meaning of programs.

**Decision (Phase 0):** use **big-step** evaluation through subset gates S0–S3.
Introduce small-step later when loop divergence proofs need a simulation
argument (Leroy-style). See `docs/formal/PLAN.md`.
-/

namespace Clox.Eval

def phase : String := "0-scaffold"

/-- Reminder: big-step is the default through S3. -/
def evalStyle : String := "big-step"

end Clox.Eval
