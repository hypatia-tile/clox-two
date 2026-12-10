import Clox.Syntax
import Clox.Value

/-!
# Resolve pass — S2 (globals + locals)

Mirrors `src/resolve.c` for the S2 fragment (no functions / upvalues yet).
Annotates variable and assignment expressions with `Binding`.

`resolveProgram` is the executable oracle. Errors: duplicate local, self-init.

Statement resolution uses an explicit `Nat` fuel so concrete programs reduce
by `rfl` / `simp` without `native_decide`.
-/

namespace Clox.Resolve

open Clox.Syntax Clox.Value

/-- Where a name binds (subset of C `ResolveKind` for S2). -/
inductive Binding where
  | local (slot : Nat)
  | global
  deriving Repr, DecidableEq

inductive ResolveError where
  | duplicateLocal (name : String)
  | selfInit (name : String)
  deriving Repr, DecidableEq

/-- Resolved expression tree (bindings on `var` / `assign`). -/
inductive ResolvedExpr where
  | literal : Value → ResolvedExpr
  | var     : String → Binding → ResolvedExpr
  | assign  : String → Binding → ResolvedExpr → ResolvedExpr
  | unary   : UnOp → ResolvedExpr → ResolvedExpr
  | binary  : ResolvedExpr → BinOp → ResolvedExpr → ResolvedExpr
  deriving Repr, DecidableEq

inductive ResolvedStmt where
  | expr    : ResolvedExpr → ResolvedStmt
  | print   : ResolvedExpr → ResolvedStmt
  /-- `bind` is `.global` or `.local slot` for the declared name. -/
  | varDecl : String → Binding → ResolvedExpr → ResolvedStmt
  | block   : List ResolvedStmt → ResolvedStmt
  deriving Repr

abbrev ResolvedProgram := List ResolvedStmt

/-- Local table entry; `depth = none` means declared but not yet defined. -/
structure LocalEntry where
  name : String
  depth : Option Nat
  deriving Repr, DecidableEq

/-- Resolver state (single top-level function scope, like C `FUNCTION_NONE`). -/
structure RState where
  locals : List LocalEntry
  scopeDepth : Nat
  deriving Repr, DecidableEq

/-- Slot 0 reserved for the callee (book / C convention). -/
def RState.init : RState where
  locals := [{ name := "", depth := some 0 }]
  scopeDepth := 0

def beginScope (σ : RState) : RState :=
  { σ with scopeDepth := σ.scopeDepth + 1 }

/-- Drop locals defined at the current depth, then leave the scope. -/
def endScope (σ : RState) : RState :=
  let rec go (newestFirst : List LocalEntry) : List LocalEntry :=
    match newestFirst with
    | [] => []
    | l :: rest =>
        if l.depth = some σ.scopeDepth then go rest else newestFirst
  { locals := (go σ.locals.reverse).reverse
    scopeDepth := σ.scopeDepth - 1 }

/-- True if `name` already exists in the current scope (C `declare_variable`). -/
def hasDuplicate (σ : RState) (name : String) : Bool :=
  let rec go : List LocalEntry → Bool
    | [] => false
    | l :: rest =>
        match l.depth with
        | some d =>
            if d < σ.scopeDepth then false
            else (l.name == name) || go rest
        | none =>
            (l.name == name) || go rest
  go σ.locals.reverse

def declare (σ : RState) (name : String) : Except ResolveError RState :=
  if σ.scopeDepth = 0 then
    pure σ
  else if hasDuplicate σ name then
    .error (.duplicateLocal name)
  else
    pure { σ with locals := σ.locals ++ [{ name := name, depth := none }] }

def define (σ : RState) : RState :=
  if σ.scopeDepth = 0 then
    σ
  else
    match σ.locals.reverse with
    | [] => σ
    | l :: rest =>
        { σ with
          locals := rest.reverse ++ [{ l with depth := some σ.scopeDepth }] }

def resolveName (σ : RState) (name : String) : Except ResolveError Binding :=
  let rec fromEnd : List LocalEntry → Nat → Except ResolveError Binding
    | [], _ => .ok .global
    | l :: newer, slot =>
        match fromEnd newer (slot + 1) with
        | .error e => .error e
        | .ok (.local s) => .ok (.local s)
        | .ok .global =>
            if l.name == name then
              match l.depth with
              | none => .error (.selfInit name)
              | some _ => .ok (.local slot)
            else
              .ok .global
  fromEnd σ.locals 0

def eraseExpr : ResolvedExpr → Expr
  | .literal v => .literal v
  | .var x _ => .var x
  | .assign x _ e => .assign x (eraseExpr e)
  | .unary op e => .unary op (eraseExpr e)
  | .binary l op r => .binary (eraseExpr l) op (eraseExpr r)

mutual
def eraseStmt : ResolvedStmt → Stmt
  | .expr e => .expr (eraseExpr e)
  | .print e => .print (eraseExpr e)
  | .varDecl x _ e => .varDecl x (eraseExpr e)
  | .block body => .block (eraseStmts body)

def eraseStmts : List ResolvedStmt → List Stmt
  | [] => []
  | s :: rest => eraseStmt s :: eraseStmts rest
end

def eraseProgram (p : ResolvedProgram) : Program :=
  eraseStmts p

/-- Expression resolve is structurally recursive on `Expr` alone. -/
def resolveExpr (σ : RState) (e : Expr) :
    Except ResolveError (ResolvedExpr × RState) :=
  match e with
  | .literal v => pure (.literal v, σ)
  | .var x =>
      match resolveName σ x with
      | .error err => .error err
      | .ok b => pure (.var x b, σ)
  | .assign x rhs =>
      match resolveExpr σ rhs with
      | .error err => .error err
      | .ok (re, σ₁) =>
          match resolveName σ₁ x with
          | .error err => .error err
          | .ok b => pure (.assign x b re, σ₁)
  | .unary op e =>
      match resolveExpr σ e with
      | .error err => .error err
      | .ok (re, σ₁) => pure (.unary op re, σ₁)
  | .binary l op r =>
      match resolveExpr σ l with
      | .error err => .error err
      | .ok (rl, σ₁) =>
          match resolveExpr σ₁ r with
          | .error err => .error err
          | .ok (rr, σ₂) => pure (.binary rl op rr, σ₂)

/-- Fuelled statement-list resolve (structural on `fuel`). -/
def resolveStmtsN : Nat → RState → List Stmt →
    Except ResolveError (List ResolvedStmt × RState)
  | 0, σ, _ => pure ([], σ)
  | _fuel + 1, σ, [] => pure ([], σ)
  | fuel + 1, σ, s :: rest =>
      match s with
      | .expr e =>
          match resolveExpr σ e with
          | .error err => .error err
          | .ok (re, σ₁) =>
              match resolveStmtsN fuel σ₁ rest with
              | .error err => .error err
              | .ok (rr, σ₂) => pure (.expr re :: rr, σ₂)
      | .print e =>
          match resolveExpr σ e with
          | .error err => .error err
          | .ok (re, σ₁) =>
              match resolveStmtsN fuel σ₁ rest with
              | .error err => .error err
              | .ok (rr, σ₂) => pure (.print re :: rr, σ₂)
      | .varDecl x e =>
          let bind : Binding :=
            if σ.scopeDepth = 0 then .global
            else .local σ.locals.length  -- next slot after declare
          match declare σ x with
          | .error err => .error err
          | .ok σ₁ =>
              match resolveExpr σ₁ e with
              | .error err => .error err
              | .ok (re, σ₂) =>
                  match resolveStmtsN fuel (define σ₂) rest with
                  | .error err => .error err
                  | .ok (rr, σ₃) => pure (.varDecl x bind re :: rr, σ₃)
      | .block body =>
          match resolveStmtsN fuel (beginScope σ) body with
          | .error err => .error err
          | .ok (rb, σ₁) =>
              match resolveStmtsN fuel (endScope σ₁) rest with
              | .error err => .error err
              | .ok (rr, σ₂) => pure (.block rb :: rr, σ₂)

/--
Fuel budget for S2 programs in this package. Large enough for the conformance
fixtures; structural on `Nat` so concrete resolves reduce by `rfl`.
-/
def resolveFuel : Nat := 64

def resolveStmts (σ : RState) (ss : List Stmt) :
    Except ResolveError (List ResolvedStmt × RState) :=
  resolveStmtsN resolveFuel σ ss

def resolveStmt (σ : RState) (s : Stmt) :
    Except ResolveError (ResolvedStmt × RState) :=
  match resolveStmts σ [s] with
  | .error err => .error err
  | .ok ([rs], σ') => pure (rs, σ')
  | .ok _ => .error (.selfInit "")  -- unreachable for well-fuelled runs

def resolveProgram (p : Program) : Except ResolveError ResolvedProgram :=
  match resolveStmts .init p with
  | .ok (rp, _) => .ok rp
  | .error e => .error e

/-! ## Fixtures aligned with `tests/unit/test_resolve.c` -/

def prog_local_print : Program :=
  [ .block
      [ .varDecl "a" (.literal (.num 1))
      , .print (.var "a")
      ]
  ]

def prog_global_print : Program :=
  [ .print (.var "a") ]

def prog_self_init : Program :=
  [ .block [ .varDecl "a" (.var "a") ] ]

def prog_dup_local : Program :=
  [ .block
      [ .varDecl "a" (.literal (.num 1))
      , .varDecl "a" (.literal (.num 2))
      ]
  ]

end Clox.Resolve
