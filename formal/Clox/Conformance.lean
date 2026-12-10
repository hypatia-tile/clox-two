import Clox.Eval
import Clox.Exec
import Clox.Syntax
import Clox.Value
import Clox.Emit
import Clox.VM
import Clox.State
import Clox.Resolve
import Clox.Chunk
import Clox.Compile
import Clox.Proofs.Preserve

/-!
# Conformance fixtures (Phase 1–3)

Oracle traces / resolve annotations aligned with smoke and unit tests.

Avoid `native_decide`: use definitional proofs (`rfl` / `simp`).
-/

namespace Clox.Conformance

open Clox.Value Clox.Syntax Clox.Eval Clox.Exec Clox.Emit Clox.VM Clox.State
open Clox.Resolve Clox.Chunk

/-! ## `tests/smoke/arith.lox` -/

def arithExpectedVals : List (Option Value) :=
  [some (.num 3), some (.num 11), some (.num 9)]

def arithExprs : List Expr :=
  [Syntax.ex_add, Syntax.ex_mul_sub, Syntax.ex_group_mul]

theorem eval_ex_add : eval Syntax.ex_add = some (.num 3) := by
  simp [eval, evalIn_ex_add]

theorem eval_ex_mul_sub : eval Syntax.ex_mul_sub = some (.num 11) := by
  simp [eval, evalIn_ex_mul_sub]

theorem eval_ex_group_mul : eval Syntax.ex_group_mul = some (.num 9) := by
  simp [eval, evalIn_ex_group_mul]

theorem arith_eval_matches_expected :
    arithExprs.map eval = arithExpectedVals := by
  simp [arithExprs, arithExpectedVals, eval_ex_add, eval_ex_mul_sub, eval_ex_group_mul]

/-- Print strings match `tests/smoke/arith.expected` (`3` / `11` / `9`). -/
theorem toString_int_3 : toString (3 : Int) = "3" := rfl
theorem toString_int_11 : toString (11 : Int) = "11" := rfl
theorem toString_int_9 : toString (9 : Int) = "9" := rfl

theorem arith_print_strings :
    [Value.toPrintString (.num 3), Value.toPrintString (.num 11),
        Value.toPrintString (.num 9)] =
      ["3", "11", "9"] := by
  simp [Value.toPrintString, toString_int_3, toString_int_11, toString_int_9]

private def topPrint (e : Expr) : Option String :=
  (compile e).bind fun code =>
    (run code []).bind fun s =>
      match s with
      | v :: _ => some (Value.toPrintString v)
      | [] => none

theorem topPrint_ex_add : topPrint Syntax.ex_add = some "3" := by
  simp [topPrint, compile, Syntax.ex_add, run, step, evalBinOp, Value.toPrintString,
        toString_int_3]

theorem topPrint_ex_mul_sub : topPrint Syntax.ex_mul_sub = some "11" := by
  simp [topPrint, compile, Syntax.ex_mul_sub, run, step, evalBinOp, Value.toPrintString,
        toString_int_11]

theorem topPrint_ex_group_mul : topPrint Syntax.ex_group_mul = some "9" := by
  simp [topPrint, compile, Syntax.ex_group_mul, run, step, evalBinOp, Value.toPrintString,
        toString_int_9]

theorem arith_compile_matches_expected :
    [topPrint Syntax.ex_add, topPrint Syntax.ex_mul_sub, topPrint Syntax.ex_group_mul] =
      [some "3", some "11", some "9"] := by
  simp [topPrint_ex_add, topPrint_ex_mul_sub, topPrint_ex_group_mul]

#eval eval Syntax.ex_add
#eval eval Syntax.ex_mul_sub
#eval eval Syntax.ex_group_mul

/-! ## `tests/smoke/vars.lox` -/

theorem runProgram_prog_vars :
    runProgram Syntax.prog_vars = some [.str "hi", .str "hi!"] := by
  simp [runProgram, Syntax.prog_vars, execsIn, execIn, evalIn, evalBinOp,
        State.empty, State.pushScope, State.popScope, State.declare, State.lookup,
        State.scopes]

theorem vars_exec_matches_expected :
    (runProgram Syntax.prog_vars).map (List.map Value.toPrintString) =
      some ["hi", "hi!"] := by
  simp [runProgram_prog_vars, Value.toPrintString]

def resolveOk (p : Program) : Bool :=
  match resolveProgram p with
  | .ok _ => true
  | .error _ => false

theorem vars_resolves_ok : resolveOk Syntax.prog_vars = true :=
  rfl

/-! ## `tests/unit/test_resolve.c` fixtures -/

def printVarBinding : ResolvedProgram → Option Binding
  | [.block [_, .print (.var _ b)]] => some b
  | [.print (.var _ b)] => some b
  | _ => none

def resolvePrintBinding (p : Program) : Option Binding :=
  match resolveProgram p with
  | .ok rp => printVarBinding rp
  | .error _ => none

theorem local_print_resolves_slot_1 :
    resolvePrintBinding prog_local_print = some (.local 1) :=
  rfl

theorem global_print_resolves_global :
    resolvePrintBinding prog_global_print = some .global :=
  rfl

def resolveErrorCode (p : Program) : Option String :=
  match resolveProgram p with
  | .error (.selfInit n) => some ("selfInit:" ++ n)
  | .error (.duplicateLocal n) => some ("dup:" ++ n)
  | .ok _ => none

theorem self_init_fails :
    resolveErrorCode prog_self_init = some "selfInit:a" :=
  rfl

theorem dup_local_fails :
    resolveErrorCode prog_dup_local = some "dup:a" :=
  rfl

def progVarsBindings : Option (Binding × Binding) :=
  match resolveProgram Syntax.prog_vars with
  | .ok [.varDecl _ _ _, .print (.var _ ba),
          .block [.varDecl _ _ _, .print (.var _ bb)]] =>
      some (ba, bb)
  | _ => none

theorem prog_vars_bindings :
    progVarsBindings = some (.global, .local 1) :=
  rfl

/-! ## Phase 4: resolve → emit → VM (`vars.lox`) -/

open Clox.Compile Clox.Proofs.Preserve

theorem vars_vm_matches_exec :
    match compileProgram Syntax.prog_vars with
    | .ok code => runCode code = runProgram Syntax.prog_vars
    | .error _ => False := by
  simp [compileProgram_prog_vars, runCode_prog_vars_code, runProgram_prog_vars]

#eval resolvePrintBinding prog_local_print
#eval resolvePrintBinding prog_global_print
#eval resolveProgram prog_self_init
#eval resolveProgram prog_dup_local
#eval progVarsBindings
#eval compileProgram Syntax.prog_vars

end Clox.Conformance

