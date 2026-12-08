# FAQ

## Why pass `Scanner*` and `VM*` instead of globals?

Crafting Interpreters uses file-scope `scanner` and `vm` globals so early
chapters stay short. That hides dependencies: any `.c` file can touch the VM,
tests share one ambient instance, and the roles of “lexer session” vs
“runtime” are unclear.

clox-two passes pointers instead:

- **Roles are explicit** in each signature (`scan_token(Scanner*)`,
  `push(VM*, Value)`).
- **Tests** can create a fresh `VM` / `Scanner` per case without reset rituals
  tied to hidden state.
- **Ownership is obvious:** `main` owns the `VM`; the parser owns a stack
  `Scanner` for one `parse()` call.

We deliberately diverged from the book here. Matching the book’s global style
is *not* a goal for this codebase.

## Why is there still a compile-session pointer on `VM`?

While `compile()` runs, the GC must see function objects that are not on the
stack yet. The emitter keeps a linked list of in-flight `EmitFun` frames and
stores the head in `vm->compiler` for `mark_compiler_roots()`. That field is
`nullptr` outside compilation — it is not a second global VM.

## Why doesn’t the AST use the GC allocator?

The AST lives only for one compile and is freed with `ast_free_program()`.
Routing those nodes through `reallocate(VM*, …)` would force the parser to
take a `VM*` and would let a mid-parse GC scan incomplete runtime state for
no benefit. AST code uses ordinary `malloc` / `realloc` / `free` via the
`AST_*` helpers in `ast.c`.

## Why tagged `Value` structs instead of NaN boxing?

Clarity for v1. NaN boxing is a later optimization; see the book’s
[optimization chapter](https://craftinginterpreters.com/optimization.html#nan-boxing)
and `docs/DESIGN.md`.
