# Architecture

High-level map of the codebase. Details live in headers next to each `.c` file.

```
source text
    │
    ▼
┌─────────┐
│ scanner │  tokens
└────┬────┘
     ▼
┌─────────┐
│ parser  │  AST (Expr / Stmt)
└────┬────┘
     ▼
┌─────────┐
│ resolve │  annotate locals / capture / upvalues / this / super
└────┬────┘
     ▼
┌──────────┐
│ compiler │  Chunk + ObjFunction nest
└────┬─────┘
     ▼
┌─────────┐
│   vm    │  stack machine; Heap owns objects / GC storage
└─────────┘
```

## Modules

| Module | Role |
|--------|------|
| `common.h` | Shared includes, `DEBUG_*` toggles, `UINT8_COUNT` |
| `heap` | Object storage, intern, temp / compile roots, client root marker |
| `memory` | `reallocate(Heap*, …)`, GC entry points |
| `ast_alloc` | Compile-scoped arena for AST nodes and parse-time arrays |
| `value` / `object` | Runtime values and heap objects (`new_*(Heap*, …)`) |
| `table` | Open-addressed hash map (strings → values / intern) |
| `chunk` | Bytecode + constant pool + line info |
| `scanner` | Hand-written lexer (`Scanner*` session, no global) |
| `ast` | Expression / statement node types |
| `parser` | Recursive-descent + Pratt parser → AST |
| `resolve` | Scope analysis; fills `ResolveInfo` on uses and capture flags on locals |
| `compiler` | AST → bytecode (`compile(Heap*, source)`); stack `Compiler` session |
| `vm` | Execute chunks; manage stack, frames, and VM GC roots |
| `debug` | Disassembler |

Pointer style: pass `Scanner*` / `Heap*` / `VM*` explicitly rather than
file-scope globals (see `docs/FAQ.md`). Headers forward-declare `Heap` and
`VM` where needed to avoid include cycles.

## Ownership

| Type | Owns | Takes |
|------|------|-------|
| `Heap` (embedded in `VM`) | every `Obj*`, intern table, allocation, GC storage, temp / compile roots | — |
| `AstProgram` | AST nodes and arrays, via its arena | — |
| `Compiler` (stack, one `compile()`) | emit nest (`EmitFun*`), emit errors | `Heap*` only |
| `VM` | stack, frames, `globals`, `init_string`, open upvalues | its `Heap` |

A garbage collection:

1. marks the heap's temp roots and the in-flight `EmitFun*` chain;
2. calls the registered client root marker (`mark_vm_roots`: stack,
   frames, globals, open upvalues, `init_string`);
3. traces and sweeps the heap.

Why the heap calls back instead of knowing `VM`: see
[FAQ](FAQ.md#why-does-heap-take-a-root-marker-callback).

## Call pipeline

`interpret(vm, source)` in `vm.c`:

1. `compile(&vm->heap, source)` → `ObjFunction*`
2. Wrap in a closure, push call frame
3. `run(vm)` until return / error

## Testing

- **Unit**: small C programs under `tests/unit/` linked against `libclox`.
- **Smoke**: Lox scripts under `tests/smoke/` compared to expected stdout.

```bash
nix develop -c meson setup build
nix develop -c meson compile -C build
nix develop -c meson test -C build
```
