import Clox.Syntax
import Clox.Chunk
import Clox.Value
import Clox.Resolve

/-!
# Emit — S0 expression compiler + S2 resolved emit

`compile` : surface S0 expressions (Phase 1; vars/assign → `none`).
`emitExpr` / `emitProgram` : resolved S2 trees → bytecode (Phase 4).
-/

namespace Clox.Emit

open Clox.Syntax Clox.Chunk Clox.Value Clox.Resolve

/-- Compile one surface expression to instructions (postfix). `none` = not S0. -/
def compile : Expr → Option (List Instr)
  | .literal v => some [.push v]
  | .var _ => none
  | .assign _ _ => none
  | .unary .neg e => (compile e).map (fun c => c ++ [.neg])
  | .unary .not e => (compile e).map (fun c => c ++ [.not])
  | .binary l .add r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.add]
  | .binary l .sub r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.sub]
  | .binary l .mul r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.mul]
  | .binary l .div r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.div]
  | .binary l .eq  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.eq]
  | .binary l .ne  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.ne]
  | .binary l .lt  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.lt]
  | .binary l .le  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.le]
  | .binary l .gt  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.gt]
  | .binary l .ge  r =>
      (compile l).bind fun cl => (compile r).map fun cr => cl ++ cr ++ [.ge]

/-- Emit a resolved expression. -/
def emitExpr : ResolvedExpr → Code
  | .literal v => [.push v]
  | .var _ (.local i) => [.getLocal i]
  | .var x .global => [.getGlobal x]
  | .assign _ (.local i) e => emitExpr e ++ [.setLocal i]
  | .assign x .global e => emitExpr e ++ [.setGlobal x]
  | .unary .neg e => emitExpr e ++ [.neg]
  | .unary .not e => emitExpr e ++ [.not]
  | .binary l .add r => emitExpr l ++ emitExpr r ++ [.add]
  | .binary l .sub r => emitExpr l ++ emitExpr r ++ [.sub]
  | .binary l .mul r => emitExpr l ++ emitExpr r ++ [.mul]
  | .binary l .div r => emitExpr l ++ emitExpr r ++ [.div]
  | .binary l .eq  r => emitExpr l ++ emitExpr r ++ [.eq]
  | .binary l .ne  r => emitExpr l ++ emitExpr r ++ [.ne]
  | .binary l .lt  r => emitExpr l ++ emitExpr r ++ [.lt]
  | .binary l .le  r => emitExpr l ++ emitExpr r ++ [.le]
  | .binary l .gt  r => emitExpr l ++ emitExpr r ++ [.gt]
  | .binary l .ge  r => emitExpr l ++ emitExpr r ++ [.ge]

/-- Emit one resolved statement (fuelled list helper below). -/
def emitStmtsN : Nat → List ResolvedStmt → Code
  | 0, _ => []
  | _fuel + 1, [] => []
  | fuel + 1, s :: rest =>
      let head : Code :=
        match s with
        | .expr e => emitExpr e ++ [.pop]
        | .print e => emitExpr e ++ [.print]
        | .varDecl x .global e => emitExpr e ++ [.defineGlobal x]
        | .varDecl _ (.local i) e => emitExpr e ++ [.setLocal i, .pop]
        | .block body => emitStmtsN fuel body
      head ++ emitStmtsN fuel rest

def emitFuel : Nat := 64

def emitStmts (ss : List ResolvedStmt) : Code :=
  emitStmtsN emitFuel ss

def emitStmt (s : ResolvedStmt) : Code :=
  emitStmts [s]

def emitProgram (p : ResolvedProgram) : Code :=
  emitStmts p

end Clox.Emit
