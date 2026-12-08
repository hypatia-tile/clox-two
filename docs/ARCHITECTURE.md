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
│   vm    │  stack machine + GC
└─────────┘
```

## Modules

| Module | Role |
|--------|------|
| `common.h` | Shared includes, `DEBUG_*` toggles, `UINT8_COUNT` |
| `memory` | `reallocate`, GC entry points |
| `value` / `object` | Runtime values and heap objects |
| `table` | Open-addressed hash map (strings → values / intern) |
| `chunk` | Bytecode + constant pool + line info |
| `scanner` | Hand-written lexer |
| `ast` (in `parser.h`) | Expression / statement node types |
| `parser` | Recursive-descent + Pratt parser → AST |
| `resolve` | Scope analysis; fills `ResolveInfo` on variable nodes |
| `compiler` | AST → bytecode |
| `vm` | Execute chunks; manage stack, frames, GC |
| `debug` | Disassembler |

## Call pipeline

`interpret(source)` in `vm.c`:

1. `compile(source)` → `ObjFunction*`
2. Wrap in a closure, push call frame
3. `run()` until return / error

## Testing

- **Unit**: small C programs under `tests/unit/` linked against `libclox`.
- **Smoke**: Lox scripts under `tests/smoke/` compared to expected stdout.

```bash
nix develop -c meson setup build
nix develop -c meson compile -C build
nix develop -c meson test -C build
```
