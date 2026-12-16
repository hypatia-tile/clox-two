# FAQ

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

See [VM_SPLIT.md](VM_SPLIT.md) for the Heap / VM / Compiler split. The
same note records that this is preparation for a later semantic /
type-check layer, not the type system itself.

## Why does `Heap` take a root-marker callback?

GC can run from `reallocate(Heap*, …)`, including during compile.
Allocation sees `Heap*` only, while execution roots (stack, frames,
globals, open upvalues, `init_string`) still live on `VM`. Heap-owned
roots (`temp_roots`, `compiler_roots`) are not enough.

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
The parser does not need `Heap*` or `VM*`. AST code uses ordinary
`malloc` / `realloc` / `free` via the `AST_*` helpers in `ast.c`.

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

## Why does the flake pin LLVM 18 instead of using `clangStdenv`?

Meson accepts `c_std=c23` only for Clang 18 or newer; older Clang gets
`c2x`. The default `clangStdenv` in our nixpkgs pin is older than that on
macOS, so the flake names `llvmPackages_18` for the compiler and for
`clang-tools`, keeping clang-format and clang-tidy on the same version.

Falling back to `c2x` in `meson.build` would also build, but then the
C standard in use depends on whichever compiler happens to be found. A newer
`llvmPackages_*` is fine; keep the version explicit.
