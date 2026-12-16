---
name: record-decision
description: Keep clox-two's docs describing the repository as it is now, and explain the design choices that teach something — in docs/DESIGN.md, docs/FAQ.md, docs/ARCHITECTURE.md or AGENTS.md — as part of the same change. Use whenever a change makes a doc statement untrue, introduces a choice a reader would question, diverges from the book, or reveals a trap; also when the owner asks to write down a decision or clean up the docs (they may ask in Japanese, e.g. "決断をdocに", "docを整理して").
---

# Docs describe the present

The docs explain clox-two as it is **now**. A reason stays when it teaches
something: why this design beats the obvious one, or a trap the code alone
does not show. History — what was tried, which pull request did it, what the
code used to look like — does not belong in the docs unless the story itself
teaches. `git log` keeps the history; the docs keep the reader's context
clean.

The same applies to `AGENTS.md` and to the skills under `.claude/skills/`.

## When to update the docs

- **Always**, when a change makes a sentence in `docs/`, `README.md`,
  `AGENTS.md` or a skill untrue. Grep for the names the change touched.
- **Add a reason** when the change introduces a choice a reader would
  question ("why not the obvious way?"), diverges from Crafting
  Interpreters' clox, or reveals a trap (like the emitter pitfall in
  `DESIGN.md`).

A bug fix with an obvious cause, or a test-only change, needs nothing.

## Where it goes

| Content | File |
|---|---|
| A design choice or rule ("we do X") | `docs/DESIGN.md`, in its section |
| A "why X instead of Y?" a reader would ask | `docs/FAQ.md`, as `## Why …?` |
| Structure of the code | `docs/ARCHITECTURE.md` |
| How to test and benchmark | `docs/TESTING.md` |
| Conventions for working in the repo | `AGENTS.md` |

When one choice shows up in two files, one holds the explanation and the
other links to it.

A plan for a multi-step change may get its own `docs/<TOPIC>.md` while the
work is in progress. When the work is done, fold what is still true into the
files above and delete the plan.

Changing anything under "Do not regress" in `AGENTS.md` needs the owner's
agreement first.

## What an explanation says

Short, in the voice of the file it goes in:

1. **The constraint** — what forces the choice.
2. **The choice** — what we do.
3. **Why** — what makes it the better option.

Mention an alternative only when the comparison teaches something (for
example, why `Heap` takes a callback instead of a `VM*`). Leave out pull
request numbers, dates, "used to", "was changed", and the list of things
that were tried along the way.

Rules from `AGENTS.md` still apply: English only; assume C basics and link
out rather than writing a tutorial.

## Cleaning up

- **Rewrite in place.** When something changes, replace the old statement.
  Do not add a note about what it replaced.
- **Removed means gone.** When a feature or plan is dropped, remove it from
  the docs.
- **Notice old history** while you are in a file. If a passage only
  records history and teaches nothing, cut it or propose cutting it.

## Committing

The doc update goes in the same pull request as the change, as its own
`docs:` commit (see the Conventional Commits table in `AGENTS.md`). In the
pull request body, list the docs that were updated, or say that none needed
to be.
