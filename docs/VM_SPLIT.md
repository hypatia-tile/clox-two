# VM split: Heap, VM, Compiler

Design memo. No code change in this note. Records why `VM` is accumulating
roles, the intended split, and how that split prepares a later semantic
analysis layer.

Related: [DESIGN.md](DESIGN.md), [ARCHITECTURE.md](ARCHITECTURE.md),
[FAQ.md](FAQ.md).

## Longer-term goal

The eventual aim is a **typed** clox: a semantic analysis layer that can
reject ill-typed programs before emit. That type system is **not** designed
here. The rules, syntax, and whether checks are static, gradual, or mixed
with runtime tests are still open.

What we can do now is separate responsibilities so a later `check` pass
does not need the interpreter. Until types are specified, every change in
this memo must stand as an ordinary refactor: clearer ownership, narrower
APIs, same bytecode and Lox semantics.

## Current pipeline

```
source → parse → AST → resolve → emit → VM
```

`resolve` is already a semantic pass. It binds names to local / upvalue /
global slots and writes `ResolveInfo` onto the AST. A future type checker
belongs beside or after resolve, and before emit:

```
parse → resolve → check → emit → VM
```

`check` does not exist yet. The split below is what makes room for it.

## Current `VM` shape

`VM` is the owner of one runtime instance. That is intentional: `main` and
tests construct a `VM`, pass `VM*` explicitly, and never use a
program-lifetime global.

The struct currently holds four roles:

| Role | Fields (today) |
|------|----------------|
| Execution | `frames`, `stack`, `stack_top`, `open_upvalues` |
| Names | `globals`, `strings`, `init_string` |
| Heap / GC | `objects`, `bytes_allocated`, `next_gc`, gray stack |
| Compile session | `Compiler` on the `compile()` stack; `vm->compiler_roots` is only the GC `EmitFun*` head |

Passing `VM*` into `compiler.c`, `chunk.c`, `object.c`, and `table.c` is
mostly about allocation and string intern, not about the stack machine.
`vm->compiler_roots` exists so the GC can mark in-flight `ObjFunction`s
that are not on the stack yet (`mark_compiler_roots`). The emit session
itself lives in `Compiler`.

`Compiler` holds the emit session (`VM*` for allocation today, `EmitFun*`
current, `had_error`). Emit helpers take `Compiler*`. `vm->compiler_roots`
is a GC registration slot, not the session itself.

`add_constant` currently `push`es / `pop`s the VM stack so a constant stays
reachable during GC. That is a compile-time root living on the execution
stack; the Heap split should move such roots off `VM`.

## Concern

`VM` is becoming a god object: one type knows execution, intern, GC, and
an in-progress compile. Call sites that only allocate or intern still
depend on the full interpreter. A later type checker would inherit that
coupling if emit and analysis keep taking `VM*`.

Keeping a single owner handle is fine. Mixing the four roles in one struct
is the problem.

## Intended layers

| Layer | Owns | Must not need |
|-------|------|----------------|
| AST / resolve / future `check` | syntax, bindings, later type notes and diagnostics | stack, frames, VM run loop |
| Compiler (emit) | in-flight chunks, locals, emit errors | VM execution |
| Heap | every `Obj*`, intern, allocation, GC storage | call frames |
| VM | stack, frames, globals, open upvalues, runtime errors | type rules |

Target types:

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
- A future `check` pass reads the AST (and resolve annotations). It may
  intern or allocate through `Heap*`. It does not take `VM*`.

`VM*` may remain a convenience at the top-level (`interpret`, `main`)
if those functions also need the heap. Lower layers should take the
narrowest pointer that matches the job.

## Suggested order

Each step must leave `meson test` and CI green, and must be justifiable
without a type system.

1. **Done.** Introduce `Compiler` and move emit errors onto it. Emit
   helpers take `Compiler*`. GC marks compiler roots through the registered
   `EmitFun*` head in `vm->compiler_roots`. Allocation still takes `VM*`.
2. Extract `Heap` from `VM`. Point `reallocate` and `new_*` at `Heap*`.
   Keep intern (`strings`) on `Heap`. Move compile-time temporary roots
   (today: `add_constant`’s stack push) off the VM stack.
3. Leave `globals` on `VM` unless a later change needs a heap-only client
   that also defines names.
4. Update `FAQ.md` / `DESIGN.md` to match the new ownership.

Do not collapse the two-pass pipeline as part of this split.

PRs can follow the same cuts: Compiler first, Heap second, docs last.

## After the split: types (later)

Only after the boundaries above exist, and only when the type rules are
chosen:

1. Decide the type vocabulary (for example `nil` / `bool` / `number` /
   `string`, then functions and classes).
2. Add a `check` pass after resolve. Early versions may only add
   diagnostics.
3. Decide whether types annotate the existing AST or produce a separate
   typed tree.
4. Decide whether runtime checks stay, shrink, or remain as a safety net.

Do not add type syntax, inference, or class subtyping as part of the
Heap / VM / Compiler split.

## Non-goals for the split

- Reintroducing a global `VM` or a global `Heap`.
- Moving the AST onto the GC heap.
- NaN boxing or other representation changes.
- Changing Lox semantics or bytecode.
- Designing or implementing the type system.

## Status

`Compiler` session landed. Next: extract `Heap` and move allocation / intern
off `VM*`. Typed clox remains a later layer.
