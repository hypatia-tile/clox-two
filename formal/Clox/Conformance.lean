import Clox.Eval
import Clox.Exec
import Clox.Syntax
import Clox.Value
import Clox.Emit
import Clox.VM
import Clox.State
import Clox.Resolve

/-!
# Conformance fixtures (Phase 1–3)

Oracle traces / resolve annotations aligned with smoke and unit tests.
-/

namespace Clox.Conformance

open Clox.Value Clox.Syntax Clox.Eval Clox.Exec Clox.Emit Clox.VM Clox.State
open Clox.Resolve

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

def resolveOk (p : Program) : Bool :=
  match resolveProgram p with
  | .ok _ => true
  | .error _ => false

theorem vars_resolves_ok : resolveOk Syntax.prog_vars = true := by
  native_decide

#eval varsTraceStrings

/-! ## `tests/unit/test_resolve.c` fixtures -/

/-- Binding of the `print` variable in a single-stmt / single-block program. -/
def printVarBinding : ResolvedProgram → Option Binding
  | [.block [_, .print (.var _ b)]] => some b
  | [.print (.var _ b)] => some b
  | _ => none

def resolvePrintBinding (p : Program) : Option Binding :=
  match resolveProgram p with
  | .ok rp => printVarBinding rp
  | .error _ => none

theorem local_print_resolves_slot_1 :
    resolvePrintBinding prog_local_print = some (.local 1) := by
  native_decide

theorem global_print_resolves_global :
    resolvePrintBinding prog_global_print = some .global := by
  native_decide

def resolveErrorCode (p : Program) : Option String :=
  match resolveProgram p with
  | .error (.selfInit n) => some ("selfInit:" ++ n)
  | .error (.duplicateLocal n) => some ("dup:" ++ n)
  | .ok _ => none

theorem self_init_fails :
    resolveErrorCode prog_self_init = some "selfInit:a" := by
  native_decide

theorem dup_local_fails :
    resolveErrorCode prog_dup_local = some "dup:a" := by
  native_decide

/-- `prog_vars`: global `a`, local `b` in the nested block. -/
def progVarsBindings : Option (Binding × Binding) :=
  match resolveProgram Syntax.prog_vars with
  | .ok [.varDecl _ _, .print (.var _ ba), .block [.varDecl _ _, .print (.var _ bb)]] =>
      some (ba, bb)
  | _ => none

theorem prog_vars_bindings :
    progVarsBindings = some (.global, .local 1) := by
  native_decide

#eval resolvePrintBinding prog_local_print
#eval resolvePrintBinding prog_global_print
#eval resolveProgram prog_self_init
#eval resolveProgram prog_dup_local
#eval progVarsBindings

end Clox.Conformance
