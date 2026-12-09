import Clox.Eval
import Clox.Exec
import Clox.Syntax
import Clox.Value
import Clox.Emit
import Clox.VM
import Clox.State

/-!
# Conformance fixtures (Phase 1–2)

Oracle traces for smoke scripts. Structured values first; pretty-print strings
match `tests/smoke/*.expected`.
-/

namespace Clox.Conformance

open Clox.Value Clox.Syntax Clox.Eval Clox.Exec Clox.Emit Clox.VM Clox.State

/-! ## `tests/smoke/arith.lox` -/

def arithExpected : List String := ["3", "11", "9"]

def arithExprs : List Expr :=
  [Syntax.ex_add, Syntax.ex_mul_sub, Syntax.ex_group_mul]

def evalPrint : Expr → Option String
  | e => (eval e).map Value.toPrintString

theorem arith_eval_matches_expected :
    arithExprs.map evalPrint = arithExpected.map some := by
  native_decide

theorem arith_compile_matches_expected :
    arithExprs.map (fun e =>
      (compile e).bind fun code =>
        (run code []).bind fun s =>
          match s with
          | v :: _ => some (Value.toPrintString v)
          | [] => none) =
      arithExpected.map some := by
  native_decide

#eval evalPrint Syntax.ex_add
#eval evalPrint Syntax.ex_mul_sub
#eval evalPrint Syntax.ex_group_mul

/-! ## `tests/smoke/vars.lox` -/

def varsExpected : List String := ["hi", "hi!"]

def varsTraceStrings : Option (List String) :=
  (runProgram Syntax.prog_vars).map fun t => t.map Value.toPrintString

theorem vars_exec_matches_expected :
    varsTraceStrings = some varsExpected := by
  native_decide

#eval varsTraceStrings

end Clox.Conformance
