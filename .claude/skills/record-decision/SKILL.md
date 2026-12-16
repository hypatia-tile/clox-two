---
name: record-decision
description: Record why clox-two is the way it is — design choices, rejected alternatives, toolchain fixes, pitfalls — in docs/ (DESIGN.md, FAQ.md, a design memo, or docs/bench/) as part of the same change. Use whenever a change involves a choice a later reader would question, diverges from the book, reverses or completes an earlier decision, or makes an existing doc statement untrue; also when the owner asks to note or write down a decision (they may ask in Japanese, e.g. "経緯を残して", "決断をdocに").
---

# Record the decision with the change

In clox-two, the history and the reasons live in `docs/`, not only in commit
messages or pull request threads. A reader who opens the repository later —
a person or an agent — should find *why* without digging through `git log`.
This skill makes that habit explicit.

## When a decision needs recording

Record it when any of these is true:

- A later reader could reasonably ask "why not the obvious way?" — for
  example, why `Heap` takes a callback instead of a `VM*`.
- The change diverges from Crafting Interpreters' clox.
- Two or more approaches were tried or seriously weighed, and one was kept.
- A bug revealed a trap that the code alone does not explain (see
  "Emitter pitfall" in `DESIGN.md`).
- A toolchain or environment choice was forced by a concrete failure, such
  as pinning a compiler version.
- A planned change is completed, abandoned, or reversed.
- The change makes a sentence somewhere in `docs/`, `README.md` or
  `AGENTS.md` untrue.

A pure bug fix with an obvious cause, or a test-only change, needs nothing
here; its commit message is enough.

## Where it goes

| Kind of record | File |
|---|---|
| A standing design choice or rule ("we do X") | `docs/DESIGN.md`, in the section it belongs to |
| A "why X instead of Y?" a reader would ask | `docs/FAQ.md`, as a `## Why …?` question |
| A multi-step change that is planned or in progress | its own memo, `docs/<TOPIC>.md`, like `docs/VM_SPLIT.md` |
| Before/after numbers behind a performance decision | `docs/bench/<topic>-compare.md` (+ `.csv`) |
| Structure of the code as it is now | `docs/ARCHITECTURE.md` |
| Conventions for working in the repo | `AGENTS.md` |

The same decision may appear in two places — a rule in `DESIGN.md` and the
reasoning in `FAQ.md` or a memo. Then one holds the full reasoning and the
other links to it (`See [VM_SPLIT.md](VM_SPLIT.md#gc-root-marker)`), so they
cannot drift apart.

Moving a decision into `DESIGN.md` under "Do not regress" in `AGENTS.md`
needs the owner's agreement; `AGENTS.md` requires an explicit decision in
`DESIGN.md` before the two-pass pipeline changes.

## What a record says

Keep it short and in the existing voice of the file. Cover, in prose:

1. **Context** — what was wrong or what forced the choice, concretely
   (the error, the constraint, the failing case).
2. **Decision** — what we do now.
3. **Why** — the reason this option won.
4. **Alternatives** — what else was tried or considered, and why it lost.
   Say "both passed `meson test`" or similar when that is true; it tells the
   reader the choice was about design, not correctness.
5. **Scope / revisit** — when the decision should be looked at again, if
   there is a natural trigger (a nixpkgs bump, a later `check` pass).

Rules from `AGENTS.md` still apply: English only; assume C basics and link
out for the rest rather than writing a tutorial.

## Keep history honest

- **Update, do not append contradictions.** When a decision changes, rewrite
  the old statement and add one sentence on what it replaced and why. Do not
  leave the old text standing next to the new one.
- **Memos carry status.** A memo like `VM_SPLIT.md` keeps its step list and
  marks each step `**Done.**`, `**Done for now.**` or dropped, with a line
  saying why. When the whole plan is finished, say so in its `## Status`
  section rather than deleting the memo.
- **Reversed work is still recorded.** If something is removed or reverted,
  note what was removed and why where a reader would look for it.
- **Search for stale mentions.** Before finishing, grep `docs/`, `README.md`
  and `AGENTS.md` for the names the change touched, and fix every sentence
  the change made untrue.

## Committing

- The doc update goes in the **same pull request** as the change it
  explains, as its own `docs:` commit after the code commit, per the
  Conventional Commits table in `AGENTS.md`. A record of an earlier decision
  with no code change is a docs-only pull request; CI skips `meson test` for
  those.
- In the pull request body, list which docs were updated, or say why none
  needed to be.
