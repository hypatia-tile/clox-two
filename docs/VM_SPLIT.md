# VM split: Heap, VM, Compiler

Design memo. No code change in this note. Records why `VM` is accumulating
roles and the intended split if we act on it.

Related: [DESIGN.md](DESIGN.md), [ARCHITECTURE.md](ARCHITECTURE.md),
[FAQ.md](FAQ.md).

## Current shape

`VM` is the owner of one runtime instance. That is intentional: `main` and
tests construct a `VM`, pass `VM*` explicitly, and never use a
program-lifetime global.

The struct currently holds four roles:

| Role | Fields (today) |
|------|----------------|
| Execution | `frames`, `stack`, `stack_top`, `open_upvalues` |
| Names | `globals`, `strings`, `init_string` |
| Heap / GC | `objects`, `bytes_allocated`, `next_gc`, gray stack |
| Compile session | `void* compiler` (`EmitFun*` head while `compile()` runs) |

Passing `VM*` into `compiler.c`, `chunk.c`, `object.c`, and `table.c` is
mostly about allocation and string intern, not about the stack machine.
The compile-session pointer exists so the GC can mark in-flight
`ObjFunction`s that are not on the stack yet (`mark_compiler_roots`).

`EmitFun` already holds emit-only state (locals, scope depth, current
function). `emit_had_error` is still a file-scope flag in `compiler.c`.

## Concern

`VM` is becoming a god object: one type knows execution, intern, GC, and
an in-progress compile. Call sites that only allocate or intern still
depend on the full interpreter. Adding more compile-time or GC bookkeeping
onto `VM` would make that worse.

Keeping a single owner handle is fine. Mixing the four roles in one struct
is the problem.

## Intended split

Three types, with `Heap` as the shared allocator:

```c
typedef struct {
  Obj* objects;
  Table strings;
  size_t bytes_allocated;
  size_t next_gc;
  Obj** gray_stack;
  int gray_count;
  int gray_capacity;
} Heap;

typedef struct {
  Heap* heap;
  CallFrame frames[FRAMES_MAX];
  int frame_count;
  Value stack[STACK_MAX];
  Value* stack_top;
  Table globals;
  ObjString* init_string;
  ObjUpvalue* open_upvalues;
} VM;

typedef struct {
  Heap* heap;
  EmitFun* current;
  bool had_error;
} Compiler;
```

Rules:

- **Compiler** sees `Heap*` only. It allocates functions, chunks, and
  interned strings. It does not read the stack or frames.
- **VM** owns execution roots (stack, frames, globals, open upvalues).
  Collection marks those roots, then walks `Heap`.
- **Heap** owns every `Obj*` and the intern table. Allocation APIs take
  `Heap*` (`reallocate(Heap*, …)`, `new_*(Heap*, …)`).
- During `compile()`, the GC must still see `Compiler.current` and its
  `EmitFun` chain. Register that root on `Heap` for the duration of
  compile; clear it afterwards. Do not store a compile session on `VM`.

`VM*` may remain a convenience at the top-level (`interpret`, `main`)
if those functions also need the heap. Lower layers should take the
narrowest pointer that matches the job.

## Suggested order

1. Introduce `Compiler` and move `vm->compiler` / `emit_had_error` onto it.
   Emit helpers take `Compiler*`. GC marks compiler roots through the
   registered `EmitFun*` head, not through `VM`.
2. Extract `Heap` from `VM`. Point `reallocate` and `new_*` at `Heap*`.
   Keep intern (`strings`) on `Heap`.
3. Leave `globals` on `VM` unless a later change needs a heap-only client
   that also defines names.

Do not collapse the two-pass pipeline as part of this split.

## Non-goals

- Reintroducing a global `VM` or a global `Heap`.
- Moving the AST onto the GC heap.
- NaN boxing or other representation changes.
- Changing Lox semantics or bytecode.

## Status

Memo only. Implementation is tracked separately after this note lands on
`main`.
