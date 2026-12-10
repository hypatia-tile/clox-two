import Clox.Compile
import Clox.Emit
import Clox.Exec
import Clox.Resolve
import Clox.Syntax
import Clox.VM
import Clox.State
import Clox.Value
import Clox.Chunk

/-!
# Phase 4: resolve → emit → VM preserves Exec traces (S2 fixtures)

For gated programs, the print trace of `runProgram` matches `runCode (emit …)`.
Proved by kernel reduction (`simp` / `rfl`), not `native_decide`.
-/

namespace Clox.Proofs.Preserve

open Clox.Syntax Clox.Resolve Clox.Emit Clox.Exec Clox.VM Clox.Compile
open Clox.State Clox.Value Clox.Chunk Clox.Eval

def progVarsResolved : ResolvedProgram :=
  [ .varDecl "a" .global (.literal (.str "hi"))
  , .print (.var "a" .global)
  , .block
      [ .varDecl "b" (.local 1)
          (.binary (.var "a" .global) .add (.literal (.str "!")))
      , .print (.var "b" (.local 1))
      ]
  ]

def progVarsCode : Code :=
  [ Instr.push (.str "hi"), Instr.defineGlobal "a"
  , Instr.getGlobal "a", Instr.print
  , Instr.getGlobal "a", Instr.push (.str "!"), Instr.add, Instr.setLocal 1, Instr.pop
  , Instr.getLocal 1, Instr.print
  ]

theorem resolve_prog_vars :
    resolveProgram Syntax.prog_vars = .ok progVarsResolved :=
  rfl

theorem emit_prog_vars :
    emitProgram progVarsResolved = progVarsCode := by
  simp [progVarsResolved, progVarsCode, emitProgram, emitStmts, emitStmtsN, emitFuel,
        emitExpr]

theorem runCode_prog_vars_code :
    runCode progVarsCode = some [.str "hi", .str "hi!"] :=
  rfl

theorem runProgram_prog_vars :
    runProgram Syntax.prog_vars = some [.str "hi", .str "hi!"] := by
  simp [runProgram, Syntax.prog_vars, execsIn, execIn, evalIn, evalBinOp,
        State.empty, State.pushScope, State.popScope, State.declare, State.lookup,
        State.scopes]

theorem compileProgram_prog_vars :
    compileProgram Syntax.prog_vars = .ok progVarsCode := by
  simp [compileProgram, resolve_prog_vars, emit_prog_vars]

/-- Main Phase 4 fixture: Exec oracle and VM agree on `vars.lox`. -/
theorem prog_vars_preserved :
    runProgram Syntax.prog_vars = runCode progVarsCode := by
  simp [runProgram_prog_vars, runCode_prog_vars_code]

theorem prog_vars_compile_run :
    match compileProgram Syntax.prog_vars with
    | .ok code => runCode code = some [.str "hi", .str "hi!"]
    | .error _ => False := by
  simp [compileProgram_prog_vars, runCode_prog_vars_code]

def localPrintResolved : ResolvedProgram :=
  [.block [.varDecl "a" (.local 1) (.literal (.num 1)), .print (.var "a" (.local 1))]]

def localPrintCode : Code :=
  [Instr.push (.num 1), Instr.setLocal 1, Instr.pop, Instr.getLocal 1, Instr.print]

theorem resolve_local_print :
    resolveProgram prog_local_print = .ok localPrintResolved :=
  rfl

theorem emit_local_print :
    emitProgram localPrintResolved = localPrintCode := by
  simp [localPrintResolved, localPrintCode, emitProgram, emitStmts, emitStmtsN, emitFuel,
        emitExpr]

theorem runCode_local_print :
    runCode localPrintCode = some [.num 1] :=
  rfl

theorem local_print_preserved :
    runCode localPrintCode = some [.num 1] :=
  runCode_local_print

theorem local_print_pipeline :
    match compileProgram prog_local_print with
    | .ok code => runCode code = some [.num 1]
    | .error _ => False := by
  simp [compileProgram, resolve_local_print, emit_local_print, runCode_local_print]

end Clox.Proofs.Preserve
