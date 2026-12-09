import Clox.Syntax
import Clox.Value

/-!
# Resolve pass — S2 (globals + locals)

Mirrors `src/resolve.c` for the S2 fragment (no functions / upvalues yet).
Annotates variable and assignment expressions with `Binding`.

`resolveProgram` is the executable oracle. Errors: duplicate local, self-init.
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
  | varDecl : String → ResolvedExpr → ResolvedStmt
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
  let rec go : Nat → Bool
    | 0 => false
    | n + 1 =>
        match σ.locals.get? n with
        | none => false
        | some l =>
            match l.depth with
            | some d =>
                if d < σ.scopeDepth then false
                else (l.name = name) || go n
            | none =>
                (l.name = name) || go n
  go σ.locals.length

/-- Declare a name in the current scope (no-op at global depth 0). -/
def declare (σ : RState) (name : String) : Except ResolveError RState :=
  if σ.scopeDepth = 0 then
    pure σ
  else if hasDuplicate σ name then
    .error (.duplicateLocal name)
  else
    pure { σ with locals := σ.locals ++ [{ name := name, depth := none }] }

/-- Mark the most recently declared local as defined. -/
def define (σ : RState) : RState :=
  if σ.scopeDepth = 0 then
    σ
  else
    match σ.locals.reverse with
    | [] => σ
    | l :: rest =>
        { σ with
          locals := rest.reverse ++ [{ l with depth := some σ.scopeDepth }] }

/-- Resolve a name to a binding; errors on self-init. -/
def resolveName (σ : RState) (name : String) : Except ResolveError Binding :=
  let rec go : Nat → Except ResolveError Binding
    | 0 => .ok .global
    | n + 1 =>
        match σ.locals.get? n with
        | none => .ok .global
        | some l =>
            if l.name = name then
              match l.depth with
              | none => .error (.selfInit name)
              | some _ => .ok (.local n)
            else
              go n
  go σ.locals.length

/-- Erase bindings back to surface syntax. -/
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
  | .varDecl x e => .varDecl x (eraseExpr e)
  | .block body => .block (eraseStmts body)

def eraseStmts : List ResolvedStmt → List Stmt
  | [] => []
  | s :: rest => eraseStmt s :: eraseStmts rest
end

def eraseProgram (p : ResolvedProgram) : Program :=
  eraseStmts p

mutual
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

def resolveStmt (σ : RState) (s : Stmt) :
    Except ResolveError (ResolvedStmt × RState) :=
  match s with
  | .expr e =>
      match resolveExpr σ e with
      | .error err => .error err
      | .ok (re, σ₁) => pure (.expr re, σ₁)
  | .print e =>
      match resolveExpr σ e with
      | .error err => .error err
      | .ok (re, σ₁) => pure (.print re, σ₁)
  | .varDecl x e =>
      match declare σ x with
      | .error err => .error err
      | .ok σ₁ =>
          match resolveExpr σ₁ e with
          | .error err => .error err
          | .ok (re, σ₂) => pure (.varDecl x re, define σ₂)
  | .block body =>
      match resolveStmts (beginScope σ) body with
      | .error err => .error err
      | .ok (rb, σ₂) => pure (.block rb, endScope σ₂)

def resolveStmts (σ : RState) (ss : List Stmt) :
    Except ResolveError (List ResolvedStmt × RState) :=
  match ss with
  | [] => pure ([], σ)
  | s :: rest =>
      match resolveStmt σ s with
      | .error err => .error err
      | .ok (rs, σ₁) =>
          match resolveStmts σ₁ rest with
          | .error err => .error err
          | .ok (rr, σ₂) => pure (rs :: rr, σ₂)
end

def resolveProgram (p : Program) : Except ResolveError ResolvedProgram :=
  match resolveStmts .init p with
  | .ok (rp, _) => .ok rp
  | .error e => .error e

/-! ## Fixtures aligned with `tests/unit/test_resolve.c` -/

/-- `{ var a = 1; print a; }` -/
def prog_local_print : Program :=
  [ .block
      [ .varDecl "a" (.literal (.num 1))
      , .print (.var "a")
      ]
  ]

/-- `print a;` (global) -/
def prog_global_print : Program :=
  [ .print (.var "a") ]

/-- `{ var a = a; }` — self-init error -/
def prog_self_init : Program :=
  [ .block [ .varDecl "a" (.var "a") ] ]

/-- `{ var a = 1; var a = 2; }` — duplicate local -/
def prog_dup_local : Program :=
  [ .block
      [ .varDecl "a" (.literal (.num 1))
      , .varDecl "a" (.literal (.num 2))
      ]
  ]

end Clox.Resolve
