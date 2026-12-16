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
│ resolve │  annotate locals / upvalues / this / super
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
| `ast_alloc` | Non-GC `malloc` helpers for AST / parse-time arrays |
| `value` / `object` | Runtime values and heap objects (`new_*(Heap*, …)`) |
| `table` | Open-addressed hash map (strings → values / intern) |
| `chunk` | Bytecode + constant pool + line info |
| `scanner` | Hand-written lexer (`Scanner*` session, no global) |
| `ast` | Expression / statement node types |
| `parser` | Recursive-descent + Pratt parser → AST |
| `resolve` | Scope analysis; fills `ResolveInfo` on variable nodes |
| `compiler` | AST → bytecode (`compile(Heap*, source)`); stack `Compiler` session |
| `vm` | Execute chunks; manage stack, frames, and VM GC roots |
| `debug` | Disassembler |

Pointer style: pass `Scanner*` / `Heap*` / `VM*` explicitly rather than
file-scope globals (see `docs/FAQ.md`). Headers forward-declare `Heap` and
`VM` where needed to avoid include cycles. The split of `Heap` / `VM` /
`Compiler` is in [VM_SPLIT.md](VM_SPLIT.md).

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
