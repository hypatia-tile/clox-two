---
name: record-decision
description: Keep clox-two's docs describing the repository as it is now, and explain the design choices that teach something — in docs/DESIGN.md, docs/FAQ.md, docs/ARCHITECTURE.md or AGENTS.md — as part of the same change. Use when the owner asks for it. Otherwise suggest it to the owner, without running it, when a change makes a doc statement untrue, introduces a choice a reader would question, diverges from the book, or reveals a trap.
---

Docs (`docs/`, `README.md`, `AGENTS.md`, `.claude/skills/`, `.cursor/skills/`) describe clox-two as it is now.

- Fix every statement the change makes untrue, in the same PR, as a `docs:` commit.
  Rewrite in place; delete what no longer exists.
- Explain a choice only when it teaches: a reader would ask "why not the obvious way?",
  it diverges from the book, or it hides a trap. Say the constraint, the choice, and why.
- No history: no PR numbers, dates, "used to", or what was tried. `git log` has it.
- Compare with the book or the obvious option, never with how this repo used to be.
- While editing a file, rewrite nearby history into the present tense too.
- Measurements are evidence, not docs: keep the conclusion they support; put the numbers in the PR.
- An in-progress plan may get its own `docs/<TOPIC>.md`; when done, fold what is
  still true into the other docs and delete it.
