# Formal package (Lean 4)

Lean 4 model of clox-two. Roadmap: [PLAN.md](PLAN.md).

## Phase 0 status

Scaffolding only: Lake package under `/formal`, module tree, Nix flake
exposes `lean4`. No proofs yet (Phase 1).

**Eval style decision:** big-step through subset gates S0–S3
(`Clox.Eval.evalStyle`).

## Build

From the repo root (Lean via the flake):

```bash
nix develop -c bash -lc 'cd formal && lake build'
```

Or enter the shell once:

```bash
nix develop
cd formal && lake build
```

Pinned toolchain: `formal/lean-toolchain` → Lean **v4.10.0**, matching
`nixpkgs` `nixos-24.11`’s `lean4` package used by the flake. Prefer the
flake’s `lean` / `lake` on `PATH` so Lake does not need a separate Elan
download.

## Layout

```
formal/
  lakefile.toml
  lean-toolchain
  Clox.lean              # library root
  Clox/
    Syntax.lean          # AST
    Value.lean
    Eval.lean            # evaluation semantics
    Resolve.lean         # pass 2a
    Chunk.lean / VM.lean
    Emit.lean / Compile.lean
    Proofs.lean          # theorems (Phase 1+)
    Conformance.lean     # C bridge (later)
```

## CI sketch

Not wired yet. Intended check:

```bash
nix develop -c bash -lc 'cd formal && lake build'
```

Keep this separate from `meson test` so C and Lean failures stay obvious.
