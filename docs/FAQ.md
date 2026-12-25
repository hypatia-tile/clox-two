# FAQ

## Why does Cursor load the record-decision skill through a link?

Claude Code reads `.claude/skills/`. Cursor reads `.cursor/skills/`, and
it also reads `.claude/skills/` for compatibility. The skill text stays
in `.claude/skills/record-decision/SKILL.md`.
`.cursor/skills/record-decision` is a symlink to that directory, so the
skill shows up in Cursor’s project skill folder and an edit still lands
in one file.

## Why pass `Scanner*`, `Heap*`, and `VM*` instead of globals?

Crafting Interpreters uses file-scope `scanner` and `vm` globals so early
chapters stay short. That hides dependencies: any `.c` file can touch the
runtime, tests share one ambient instance, and roles blur together.

clox-two passes pointers instead:

- **Roles are explicit.** The lexer takes `Scanner*`. Allocation, intern,
  chunk writes, and tables take `Heap*`. The stack machine takes `VM*`.
- **Call sites stay narrow.** Emit and a later `check` pass can allocate
  through `Heap*` without seeing the stack or frames.
- **Tests** can create a fresh `VM` (with its embedded `Heap`) and a stack
  `Scanner` per case.
- **Ownership is obvious:** `main` owns the `VM`; the parser owns a
  `Scanner` for one `parse()` call; `compile()` owns a stack `Compiler`
  for one emit.

Passing pointers costs nothing measurable: on the `bench/` workloads under
`debugoptimized`, medians match the global style within noise.

We deliberately diverged from the book here. Matching the book’s global
style is *not* a goal for this codebase.

## Why is there a separate `Compiler`?

Emit needs a current function nest, local slots, and an error flag. That
state lives only while `compile()` runs. A stack `Compiler` owns it.
`VM` keeps execution state and does not store the emit session.

## Why does the heap hold compile and temporary roots?

While `compile()` runs, the GC must see function objects that are not on
the stack yet. `Compiler` publishes the in-flight `EmitFun*` list in
`heap->compiler_roots` for `mark_compiler_roots()`. That field is
`nullptr` outside compilation. It is a GC root slot, not the emit session.

`add_constant` and string intern also pin in-flight values with
`heap_push_temp` so those roots stay off the VM stack.

See [ARCHITECTURE.md](ARCHITECTURE.md#ownership) for who owns what.

## Why does `Heap` take a root-marker callback?

GC can run from `reallocate(Heap*, …)`, including during compile.
Allocation sees `Heap*` only, while execution roots (stack, frames,
globals, open upvalues, `init_string`) live on `VM`. Heap-owned
roots (`temp_roots`, `compiler_roots`) are not enough.

Storing a `VM*` on `Heap` and walking VM fields in `memory.c` would work
just as well, but it ties `Heap` to the interpreter. Instead `Heap` holds a
`HeapMarkRootsFn` and a `void*` context, asks its client to mark roots, and
never includes `vm.h`. `init_vm` registers `mark_vm_roots`; a heap-only
client, such as a later `check` pass, can register its own.

The `void*` context exists so `Heap` can call back without knowing the
client type. The name `HeapMarkRootsFn` is local to this tree; it records
that role.

## Why doesn’t the AST use the GC allocator?

The AST lives only for one compile. `AstProgram` owns an arena, and
`ast_free_program()` destroys that arena. The parser does not need
`Heap*` or `VM*`. AST nodes and parse-time arrays come from the arena,
not from `reallocate(Heap*, …)`. The checks for that arena are in
[TEST_PLAN.md](TEST_PLAN.md#arena).

## Why does expression parsing use a Pratt parser?

A precedence table lets one loop handle prefix operators, infix
operators, calls, and assignment. The book’s jlox parser uses the same
shape. `parse_precedence()` keeps consuming infix operators while the
next token binds at least as tightly as the caller requested.
`binary()` asks for a tighter right-hand parse, so operators of equal
precedence group to the left. See
[ARCHITECTURE.md](ARCHITECTURE.md#pratt-parser).

## Why is the AST a pointer tree instead of a dense index array?

A pointer tree matches the recursive parser: `binary()` already holds the
left child, parses the right child, and links both into a new parent.
Resolve and emit walk those pointers. A dense array of indexes would make
allocation a few append-only tables, but every walk would chase indexes
instead of pointers. The compile-scoped arena already frees the whole
tree at once, so the pointer tree does not need per-node `free`.

Nodes are allocated in parse order. For `1 + 2`, the two literals are
allocated before the `EXPR_BINARY` parent. The tree shape and the arena
order are therefore different; see
[ARCHITECTURE.md](ARCHITECTURE.md#parse-to-ast).

## Why must `AstProgram` be zero-initialized before `parse()`?

`parse()` calls `arena_init()` on `out->arena` and does not inspect a
previous arena. A zero-initialized `AstProgram`, or one already released
with `ast_free_program()`, has a null chunk list. Reusing a live program
without freeing it first leaks the old arena. The parse and free order
is a test viewpoint in [TEST_PLAN.md](TEST_PLAN.md#arena).

## Why is an unbound local slot `-1` instead of `0`?

Slot 0 is reserved for the callee or receiver. `0` is therefore a real
local slot, so an unbound `LocalBinding` uses `LOCAL_SLOT_NONE` (`-1`).
A global use leaves `ResolveInfo.index` as `RESOLVE_INDEX_NONE`. The
binding checks are in [TEST_PLAN.md](TEST_PLAN.md#resolve).

## Why tagged `Value` structs instead of NaN boxing?

Clarity for v1. NaN boxing is a later optimization; see the book’s
[optimization chapter](https://craftinginterpreters.com/optimization.html#nan-boxing)
and `docs/DESIGN.md`.

## Criterion (or Google Benchmark) vs the custom `bench_runner`?

**Stay with the custom harness** for clox-two’s current goals. Revisit a
heavyweight framework only if we start microbenchmarking C internals with
statistical CI gates.

| Need | Custom `bench/` | Criterion-like framework |
|------|-----------------|---------------------------|
| Time whole `interpret(script)` / `.lox` workloads | Natural fit | Awkward (framework owns the loop) |
| Compare two git SHAs / two `clox` binaries | Easy (same scripts, two builds) | Extra wiring |
| Keep the tree plain C23 + Meson + Nix | Already there | Often C++17 (e.g. [p-ranav/criterion](https://github.com/p-ranav/criterion)) or a large dep |
| Learner-readable timing code | ~100 lines | Macro DSL + dependency story |
| Warmup, outlier trim, JSON reports, significance tests | Weak today (fixed repeats + median) | Strong |

Notes on names:

- **[Snaipe/Criterion](https://github.com/Snaipe/Criterion)** is a **C unit-test** framework, not a bench tool.
- **[p-ranav/criterion](https://github.com/p-ranav/criterion)** / **[Google Benchmark](https://github.com/google/benchmark)** are **C++** microbench libraries.
- **[Rust criterion](https://github.com/bheisler/criterion.rs)** does not apply to this C VM.

Optional *process-level* helper that does **not** replace `bench_runner`:
[hyperfine](https://github.com/sharkdp/hyperfine) — great for shelling out to
`./clox path.lox` across builds; can live in the Nix shell later without
coupling into `libclox`.

When to reconsider a real microbench library: measuring opcode dispatch,
hash probes, or allocator paths in isolation, with confidence intervals and
regression detection. Until then, improve the custom runner (steady clock,
CSV, documented medians) instead of adding a framework.

## Should tests wait until the interpreter is easier to test?

Write the tests that the current entry points already allow. A test can
create a fresh `Scanner`, `VM`, and `Heap`, then call `parse()`,
`resolve()`, `compile()`, or `interpret()`. Those seams are why the
pointer style exists; see
[Why pass Scanner, Heap, and VM instead of globals?](#why-pass-scanner-heap-and-vm-instead-of-globals).

Change the implementation for testability only when a check cannot see
the contract it is meant to pin. Printed output can stay right while
emit chooses `OP_POP` instead of `OP_CLOSE_UPVALUE`, until a closure
escapes. The REPL loop lives in `main`, so calling `interpret()` twice
does not exercise the prompt or a line of input. A narrow entry is
enough in those cases: let a test read the chunk that `compile()`
returns, or run the REPL against a `VM*` and an input stream. Keep Lox
semantics and the two-pass pipeline unchanged.

Some hard cases need no production change. `collect_garbage()` is
already callable, so a test does not need a lower GC threshold. The
constant-count and jump-distance limits can be reached by generating
the source inside the test.

## Why is the test plan separate from the testing guide?

[TESTING.md](TESTING.md) is the runner: suites, commands, CI, and
benchmarks. [TEST_PLAN.md](TEST_PLAN.md) is the checklist of
observations, the groups those observations fall into, and the technique
that chooses cases. Design reasons stay in [DESIGN.md](DESIGN.md),
[ARCHITECTURE.md](ARCHITECTURE.md), and this FAQ. The plan links to
those pages instead of repeating them.

## Why does the flake pin LLVM 18?

Meson accepts `c_std=c23` only for Clang 18 or newer; with older Clang,
`meson setup` fails. The default `clangStdenv` in our nixpkgs pin is older
than that on macOS, so the flake names `llvmPackages_18` for the compiler
and for `clang-tools`, keeping clang-format and clang-tidy on the same
version.
