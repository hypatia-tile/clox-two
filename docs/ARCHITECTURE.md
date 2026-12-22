# Architecture

High-level map of the codebase. Details live in headers next to each `.c` file.

```mermaid
flowchart TD
  src["source text"] --> scanner["scanner: tokens"]
  scanner --> parser["parser: AST Expr / Stmt"]
  parser --> resolve["resolve: locals, capture, upvalues, this, super"]
  resolve --> compiler["compiler: Chunk + nested ObjFunction"]
  compiler --> vm["vm: stack machine; Heap owns objects"]
```

## Parse to AST

The parser builds a pointer tree. Each `Expr` or `Stmt` is a separate
arena allocation. Children are pointers, not indexes. Resolve later writes
annotations onto those same nodes; it does not rebuild the tree.

`1 + 2`:

```mermaid
flowchart TD
  start["parse_precedence"] --> n1["read NUMBER 1"]
  n1 --> lit1["EXPR_LITERAL 1"]
  lit1 --> plus["read PLUS"]
  plus --> binary["binary"]
  binary --> n2["read NUMBER 2"]
  n2 --> lit2["EXPR_LITERAL 2"]
  lit1 --> node["EXPR_BINARY PLUS"]
  lit2 --> node
```

```mermaid
flowchart TD
  bin["EXPR_BINARY PLUS"]
  left["EXPR_LITERAL 1"]
  right["EXPR_LITERAL 2"]
  bin --> left
  bin --> right
```

`print 1 + 2;`:

```mermaid
flowchart TD
  printStmt["STMT_PRINT"] --> bin["EXPR_BINARY PLUS"]
  bin --> one["EXPR_LITERAL 1"]
  bin --> two["EXPR_LITERAL 2"]
```

`a + b + c;` is left-associative, so the tree is `(a + b) + c`:

```mermaid
flowchart TD
  stmt["STMT_EXPRESSION"] --> top["EXPR_BINARY PLUS"]
  top --> left["EXPR_BINARY PLUS"]
  top --> c["EXPR_VARIABLE c"]
  left --> a["EXPR_VARIABLE a"]
  left --> b["EXPR_VARIABLE b"]
```

`{ var a = 1; print a; }`:

```mermaid
flowchart TD
  block["STMT_BLOCK"] --> var["STMT_VAR a"]
  block --> printStmt["STMT_PRINT"]
  var --> lit["EXPR_LITERAL 1"]
  printStmt --> name["EXPR_VARIABLE a"]
```

Arena order follows parse order, not the picture of the tree. For
`1 + 2`, the left literal is allocated first, then the right literal,
then the parent. The parent stores pointers to the earlier nodes.

```mermaid
flowchart LR
  lit1["LITERAL 1"] --> lit2["LITERAL 2"] --> parent["BINARY PLUS"]
  parent -.->|left| lit1
  parent -.->|right| lit2
```

For `a + b + c;`:

```mermaid
flowchart LR
  a["VAR a"] --> b["VAR b"] --> ab["BINARY a+b"] --> c["VAR c"] --> abc["BINARY top"] --> stmt["STMT_EXPRESSION"]
  ab -.->|left| a
  ab -.->|right| b
  abc -.->|left| ab
  abc -.->|right| c
  stmt -.->|expression| abc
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
