import Clox.Resolve
import Clox.Syntax

/-!
# Resolve erasure (expressions)

Successful resolution only annotates bindings on expressions; erasing them
recovers the surface `Expr`. Full program erasure is deferred.
-/

namespace Clox.Proofs.Resolve

open Clox.Syntax Clox.Resolve

theorem eraseExpr_resolveExpr (σ : RState) (e : Expr) (re : ResolvedExpr)
    (σ' : RState) (h : resolveExpr σ e = .ok (re, σ')) :
    eraseExpr re = e := by
  induction e generalizing σ re σ' with
  | literal v =>
      simp [resolveExpr] at h; obtain ⟨rfl, rfl⟩ := h; rfl
  | var x =>
      simp only [resolveExpr] at h
      cases hn : resolveName σ x with
      | error _ => simp [hn] at h
      | ok b => simp [hn] at h; obtain ⟨rfl, rfl⟩ := h; rfl
  | assign x rhs ih =>
      simp only [resolveExpr] at h
      cases he : resolveExpr σ rhs with
      | error _ => simp [he] at h
      | ok p =>
          obtain ⟨re₀, σ₁⟩ := p
          simp [he] at h
          cases hn : resolveName σ₁ x with
          | error _ => simp [hn] at h
          | ok b =>
              simp [hn] at h
              obtain ⟨rfl, rfl⟩ := h
              exact congrArg (Expr.assign x) (ih σ re₀ σ' he)
  | unary op e ih =>
      simp only [resolveExpr] at h
      cases he : resolveExpr σ e with
      | error _ => simp [he] at h
      | ok p =>
          obtain ⟨re₀, σ₁⟩ := p
          simp [he] at h
          obtain ⟨rfl, rfl⟩ := h
          exact congrArg (Expr.unary op) (ih σ re₀ σ' he)
  | binary l op r ihl ihr =>
      simp only [resolveExpr] at h
      cases hl : resolveExpr σ l with
      | error _ => simp [hl] at h
      | ok pl =>
          obtain ⟨rl, σ₁⟩ := pl
          simp [hl] at h
          cases hr : resolveExpr σ₁ r with
          | error _ => simp [hr] at h
          | ok pr =>
              obtain ⟨rr, σ₂⟩ := pr
              simp [hr] at h
              obtain ⟨rfl, rfl⟩ := h
              have hl' := ihl σ rl σ₁ hl
              have hr' := ihr σ₁ rr σ' hr
              simp [eraseExpr, hl', hr']

end Clox.Proofs.Resolve
