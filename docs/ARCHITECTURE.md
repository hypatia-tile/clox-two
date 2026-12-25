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

## Pratt parser

Expression parsing is a Pratt parser in `parse_precedence()`. Each token
type has a `ParseRule`: an optional prefix function, an optional infix
function, and a precedence. A higher precedence binds tighter.

| Precedence | Operators |
|------------|-----------|
| `PREC_CALL` | `(` `.` |
| `PREC_UNARY` | `!` `-` |
| `PREC_FACTOR` | `*` `/` |
| `PREC_TERM` | `+` `-` |
| `PREC_COMPARISON` | `<` `>` `<=` `>=` |
| `PREC_EQUALITY` | `==` `!=` |
| `PREC_AND` | `and` |
| `PREC_OR` | `or` |
| `PREC_ASSIGNMENT` | `=` |

`expression()` starts at `PREC_ASSIGNMENT`, the lowest binding level.

```mermaid
flowchart TD
  start["parse_precedence P"] --> adv["advance"]
  adv --> prefix["prefix rule builds the left expression"]
  prefix --> check{"current token precedence >= P?"}
  check -->|yes| infix["advance and run infix rule<br/>left expression becomes the new expr"]
  infix --> check
  check -->|no| done["return expr"]
```

An infix rule receives the expression already parsed on its left.
`binary()` then parses the right operand at one level tighter than its
own operator. That makes `+`, `-`, `*`, and `/` left-associative: a
following operator of the same precedence stays outside the right-hand
parse.

`1 + 2 * 3` becomes `1 + (2 * 3)`:

```mermaid
flowchart TD
  expr["expression: parse_precedence ASSIGNMENT"] --> one["prefix: LITERAL 1"]
  one --> plus{"PLUS precedence TERM >= ASSIGNMENT"}
  plus --> binPlus["binary left = 1"]
  binPlus --> rhs["parse_precedence FACTOR"]
  rhs --> two["prefix: LITERAL 2"]
  two --> star{"STAR precedence FACTOR >= FACTOR"}
  star --> binStar["binary left = 2"]
  binStar --> three["parse_precedence UNARY: LITERAL 3"]
  three --> mul["BINARY STAR"]
  two --> mul
  mul --> add["BINARY PLUS"]
  one --> add
```

```mermaid
flowchart TD
  plus["EXPR_BINARY PLUS"]
  one["EXPR_LITERAL 1"]
  star["EXPR_BINARY STAR"]
  two["EXPR_LITERAL 2"]
  three["EXPR_LITERAL 3"]
  plus --> one
  plus --> star
  star --> two
  star --> three
```

`1 * 2 + 3` becomes `(1 * 2) + 3`. After `1 * 2`, the next token is `+`.
`PREC_TERM` is below the `PREC_UNARY` requested by the `*` parse, so that
inner parse returns `2`. The outer `+` then takes `(1 * 2)` as its left
child.

```mermaid
flowchart TD
  plus["EXPR_BINARY PLUS"]
  star["EXPR_BINARY STAR"]
  one["EXPR_LITERAL 1"]
  two["EXPR_LITERAL 2"]
  three["EXPR_LITERAL 3"]
  plus --> star
  plus --> three
  star --> one
  star --> two
```

Assignment is a prefix/infix special case on names, not a `binary()`
call. `variable()` accepts `=` only when `can_assign` is true, which is
when the current precedence is `PREC_ASSIGNMENT` or lower. The right-hand
side is a full `expression()`, so `a = b = c` groups to the right.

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
- **CLI**: `tests/cli/run_cli.sh` checks `clox` exit codes.

How to run the suite is in [TESTING.md](TESTING.md). The observations
those tests check are in [TEST_PLAN.md](TEST_PLAN.md).
