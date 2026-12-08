import Clox.Eval
import Clox.Syntax
import Clox.Value
import Clox.Emit
import Clox.VM
import Clox.Proofs.ExprCompile

/-!
# Conformance fixtures (Phase 1)

Oracle traces for the arithmetic smoke script. Structured values first;
pretty-print strings match `tests/smoke/arith.expected`.
-/


namespace Clox.Conformance

open Clox.Value Clox.Syntax Clox.Eval Clox.Emit Clox.VM
open Clox.Proofs.ExprCompile

/-- Expected prints for `tests/smoke/arith.lox` (expression results only). -/
def arithExpected : List String := ["3", "11", "9"]

def arithExprs : List Expr :=
  [Syntax.ex_add, Syntax.ex_mul_sub, Syntax.ex_group_mul]

def evalPrint : Expr → Option String
  | e => (eval e).map Value.toPrintString

theorem arith_eval_matches_expected :
    arithExprs.map evalPrint = arithExpected.map some := by
  native_decide

/-- Same results via the compiler + VM (empty initial stack). -/
theorem arith_compile_matches_expected :
    arithExprs.map (fun e =>
      (run (compile e) []).bind fun s =>
        match s with
        | v :: _ => some (Value.toPrintString v)
        | [] => none) =
      arithExpected.map some := by
  -- Concrete evaluation is decidable; aligns with `compile_correct_nil`.
  native_decide

#eval evalPrint Syntax.ex_add
#eval evalPrint Syntax.ex_mul_sub
#eval evalPrint Syntax.ex_group_mul

end Clox.Conformance
