# FAQ

## Why pass `Scanner*`, `Heap*`, and `VM*` instead of globals?

Crafting Interpreters uses file-scope `scanner` and `vm` globals so early
chapters stay short. That hides dependencies: any `.c` file can touch the VM,
tests share one ambient instance, and the roles of “lexer session” vs
“runtime” are unclear.

clox-two passes pointers instead:

- **Roles are explicit** in each signature (`scan_token(Scanner*)`,
  `reallocate(Heap*, …)`, `push(VM*, Value)`).
- **Tests** can create a fresh `VM` / `Scanner` per case without reset rituals
  tied to hidden state.
- **Ownership is obvious:** `main` owns the `VM` (and its embedded `Heap`);
  the parser owns a stack `Scanner` for one `parse()` call.

We deliberately diverged from the book here. Matching the book’s global style
is *not* a goal for this codebase.

## Why does the heap hold compile and temporary roots?

While `compile()` runs, the GC must see function objects that are not on the
stack yet. The emit session lives in a stack `Compiler` (`current` nest and
`had_error`). `Compiler` publishes the `EmitFun*` list in
`heap->compiler_roots` for `mark_compiler_roots()`. That field is
`nullptr` outside compilation — it is not the emit session and not a
second global VM.

`add_constant` and string intern also pin in-flight values with
`heap_push_temp` so those roots stay off the VM stack.

See [VM_SPLIT.md](VM_SPLIT.md) for the Heap / VM / Compiler split. The
same note records that this is preparation for a later semantic /
type-check layer, not the type system itself.

## Why does `Heap` take a root-marker callback?

GC can run from `reallocate(Heap*, …)`, including during compile. After
the split, allocation sees `Heap*` only, while execution roots (stack,
frames, globals, open upvalues, `init_string`) still live on `VM`.
Heap-owned roots (`temp_roots`, `compiler_roots`) are not enough.

Two designs were implemented and both passed `meson test`:

- Store a `VM*` on `Heap` and mark VM roots inside `memory.c`.
- Register a client callback: `HeapMarkRootsFn` plus a `void*` context.

The callback is kept. `Heap` asks its client to mark roots and does not
include `vm.h`. Today `init_vm` registers `mark_vm_roots`. A later
heap-only client, such as a `check` pass, can register its own marker.

The `void*` context exists so `Heap` can call back without knowing the
client type. The name `HeapMarkRootsFn` is local to this tree; it records
that role.

See [VM_SPLIT.md](VM_SPLIT.md#gc-root-marker) for the same decision.

## Why doesn’t the AST use the GC allocator?

The AST lives only for one compile and is freed with `ast_free_program()`.
Routing those nodes through `reallocate(Heap*, …)` would force the parser
to take a `Heap*` and would let a mid-parse GC scan incomplete runtime
state for no benefit. AST code uses ordinary `malloc` / `realloc` / `free`
via the `AST_*` helpers in `ast.c`.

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
