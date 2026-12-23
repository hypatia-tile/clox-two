# Design notes

This document records intentional design choices for **clox-two**.
It is not a tutorial; see [ARCHITECTURE.md](ARCHITECTURE.md) for structure
and the [Crafting Interpreters](https://craftinginterpreters.com/) book for
Lox semantics.

## Goals

1. **Two-pass frontend → backend**, instead of the book’s single-pass
   parse-and-emit compiler.
2. **Plain C23** that a reader who already knows pointers and `malloc`
   can follow without clever macros or heavy abstraction.
3. **Nix flake + Meson** so the toolchain (Clang C23, Meson, Ninja) is
   reproducible. The flake pins LLVM 18; see
   [FAQ](FAQ.md#why-does-the-flake-pin-llvm-18).

## Why two passes?

The book’s clox compiler interleaves Pratt parsing with bytecode emission.
That is compact, but local-variable allocation, upvalues, and jump patching
live inside the parser. Separating phases keeps each file smaller and makes
unit testing easier. Capture belongs to resolve for the same reason: a use
can be resolved before a later nested function captures that local, so the
flag on the use is not enough to decide whether scope exit must close it.

| Pass | Input | Output |
|------|-------|--------|
| **1. Parse** | source text | AST (`Expr` / `Stmt`) |
| **2. Resolve + emit** | AST | `Chunk` of bytecode (+ nested function chunks) |

A later `check` pass would sit after resolve and before emit; see
[Later: typed clox](#later-typed-clox).

Resolution walks the AST once, annotating each variable use with a
*slot depth* (local) or *upvalue index* (closed-over), and recording on
each local whether a nested function captured it. Emission then walks the
same tree, writes opcodes from those annotations, and at scope exit emits
`OP_CLOSE_UPVALUE` or `OP_POP` from the local’s capture flag. Forward
references inside a function body are naturally fine because names are
resolved on a complete tree.

The AST is a pointer tree. `binary()` keeps the already-parsed left
operand, parses the right operand, then allocates the parent and stores
both child pointers. `a + b + c` therefore becomes `(a + b) + c`. See
[ARCHITECTURE.md](ARCHITECTURE.md#parse-to-ast) for the parse and memory
diagrams, and [ARCHITECTURE.md](ARCHITECTURE.md#pratt-parser) for
precedence and associativity.

Useful background (not assumed knowledge here):

- [Abstract syntax trees](https://en.wikipedia.org/wiki/Abstract_syntax_tree)
- [Name resolution / binding](https://en.wikipedia.org/wiki/Name_resolution)
- [Bytecode](https://en.wikipedia.org/wiki/Bytecode)

## What we keep from the book

- Value representation (NaN-boxing is **not** used in v1; tagged `Value`
  structs are clearer for learners).
- Opcode set is intentionally close to Bob Nystrom’s clox so chapter
  comparisons stay meaningful.
- Mark-and-sweep GC with a gray stack (same algorithm; see
  [Tracing garbage collection](https://en.wikipedia.org/wiki/Tracing_garbage_collection)).
- Hash table for globals and string interning.

## What we change

| Topic | Book clox | clox-two |
|-------|-----------|----------|
| Compiler | Single-pass | AST → resolve → emit |
| Scanner / Heap / VM | File-scope globals | Explicit **`Scanner*`** / **`Heap*`** / **`VM*`** (see [FAQ](FAQ.md)) |
| C standard | C99-ish | **C23** (`nullptr`, `typeof` where helpful) |
| Build | Make | **Meson** |
| Environment | ad hoc | **Nix flake** |
| Tests | mostly manual | unit, smoke, and CLI under Meson |

## Memory ownership (v1 rules)

Keep ownership boring so readers can audit leaks by eye:

- Callers pass an explicit **`Heap*`** into runtime / GC allocation
  (`reallocate`, `new_*`, chunk writes, tables). There is no
  program-lifetime global `VM` or `Heap`.
- The **Heap** owns all heap `Obj*` values and the intern table. The **VM**
  owns the open-upvalue list and execution roots. GC asks the client to
  mark those roots through `HeapMarkRootsFn`; see [FAQ](FAQ.md).
- The **compiler** owns the AST for the duration of one `compile()` call,
  then frees it after emission (or on error). `AstProgram` owns a
  compile-scoped arena (`ast_alloc.h`); nodes and arrays come from that
  arena, not from `reallocate(Heap*, …)`. Each node is its own
  allocation, and children are pointers. Growing an array allocates a new
  block, copies the old contents, and leaves the old block until
  `arena_destroy`. Resolve annotations stay on the AST nodes.
  `parse()` expects `*out` to be zero-initialized, or already released
  with `ast_free_program()`.
- **Chunks** are owned by `ObjFunction` objects once compilation finishes.
- Strings are interned in the heap’s string table; equal contents share one
  `ObjString`.
- During emit, a stack `Compiler` owns the in-flight `EmitFun` list and
  emit errors. `heap->compiler_roots` holds that `EmitFun*` head only so
  the GC can mark half-built functions; it is `nullptr` outside `compile()`.
  Compile-time temporaries use `heap_push_temp`, not the VM stack.
- Each layer takes the **narrowest pointer** that fits its job. The
  compiler sees `Heap*` only and never the stack or frames. `VM*` appears
  only at the top (`interpret`, `main`). See
  [ARCHITECTURE.md](ARCHITECTURE.md#ownership) for the full table.

## Error handling

- Lexer/parser: report with line number, synchronize at statement boundaries.
- Resolver: duplicate local, self-init, invalid `return`, invalid
  `this` / `super`, self-inheritance, and the local and upvalue limits.
  An undeclared global fails at runtime.
- Runtime: `runtime_error` unwinds call frames and returns
  `INTERPRET_RUNTIME_ERROR`.

The cases for each pass are in [TEST_PLAN.md](TEST_PLAN.md).

No `longjmp` in v1. Errors propagate with `bool` / status enums.

## Emitter pitfall: class + superclass scopes

When emitting a subclass, the compiler opens a synthetic scope for the
`super` local *after* the class has been bound. Whether that binding is a
**global** or a **local** must be decided from the scope depth *before*
`super` is introduced. Using `scope_depth == 0` after `begin_scope()` for
`super` incorrectly treats a top-level class as a local and emits
`OP_GET_LOCAL 0` (the script closure) for `OP_METHOD`, which corrupts the
heap. The emitter therefore records `class_is_local` up front.

## Later: typed clox

The longer-term aim is a semantic layer that rejects ill-typed programs
before emit:

```
parse → resolve → check → emit → VM
```

`check` reads the AST and its resolve annotations. It may allocate or
intern through `Heap*`, and registers its own root marker if it needs one;
it does not take `VM*`. The type vocabulary, whether types annotate the
existing AST or build a separate tree, and how much runtime checking stays
are all undecided.

## Non-goals for v1

- NaN boxing
- Computed gotos / threaded interpreter
- Tail-call optimization
- REPL multi-line editing beyond a simple prompt
- Compatibility with every edge-case of the book’s reference output

## References

- Book: [Crafting Interpreters — A Bytecode Virtual Machine](https://craftinginterpreters.com/a-bytecode-virtual-machine.html)
- Meson: [Meson C project tutorial](https://mesonbuild.com/Tutorial.html)
- Nix flakes: [Nix flakes](https://nix.dev/concepts/flakes.html)
- C23 overview: [C23 feature summary (cppreference)](https://en.cppreference.com/w/c/23)
- Repo conventions: [AGENTS.md](../AGENTS.md), [FAQ.md](FAQ.md)
