# VM split: Heap, VM, Compiler

Design memo. Records why `VM` was accumulating roles, the intended split,
and how that split prepares a later semantic analysis layer.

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

## Current ownership

`VM` is the owner of one runtime instance. That is intentional: `main` and
tests construct a `VM`, pass `VM*` explicitly, and never use a
program-lifetime global.

| Layer | Owns |
|-------|------|
| `Heap` (embedded on `VM`) | every `Obj*`, intern table, allocation, GC storage, compile / temp roots |
| `Compiler` | emit nest (`EmitFun*`), emit errors; holds `Heap*` only |
| `VM` | stack, frames, `globals`, `init_string`, open upvalues |

Allocation APIs take `Heap*` (`reallocate`, `new_*`, chunk writes, tables).
`compile(Heap*, source)` does not take `VM*`.

GC collection:

1. Mark heap temp roots and the in-flight `EmitFun*` chain.
2. Call the registered client root marker (today: `VM` stack, frames,
   globals, open upvalues, `init_string`).
3. Trace and sweep the `Heap`.

`add_constant` and string intern use `heap_push_temp` / `heap_pop_temp`
instead of the VM stack.

`globals` stay on `VM`. A later heap-only client that also defines names
can revisit that.

## GC root marker

`reallocate(Heap*, …)` may collect while the allocator cannot see `VM`.
Execution roots still belong to the client of the heap.

Implemented alternatives:

| Design | Result |
|--------|--------|
| `Heap` holds `VM*` and `memory.c` walks VM fields | Tests passed. Couples Heap to the interpreter type. |
| `Heap` holds `HeapMarkRootsFn` and `void* ctx` | Tests passed. Heap stays independent of `VM`. |

The callback is the current design. `init_vm` calls
`heap_set_root_marker(&vm->heap, mark_vm_roots, vm)`. `collect_garbage`
marks heap temps and compiler roots, then calls the registered marker.

This is a local decision from the Heap extract, not a name taken from
an external API. The function pointer is how C records “the client marks
its own roots.”

## Concern that motivated the split

`VM` was becoming a god object: one type knew execution, intern, GC, and
an in-progress compile. Call sites that only allocated or interned still
depended on the full interpreter. A later type checker would inherit that
coupling if emit and analysis kept taking `VM*`.

Keeping a single owner handle is fine. Mixing the four roles in one struct
was the problem.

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

The implementation embeds `Heap` on `VM` so `init_vm` stays a single
stack object. Call sites still pass `Heap*`. Extra heap fields
(`temp_roots`, `compiler_roots`, root-marker callback) exist for GC.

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

1. **Done.** Introduce `Compiler` and move emit errors onto it.
2. **Done.** Extract `Heap` from `VM`. Point `reallocate` and `new_*` at
   `Heap*`. Keep intern (`strings`) on `Heap`. Move compile-time temporary
   roots off the VM stack.
3. **Done for now.** Leave `globals` on `VM`.
4. **Done.** `FAQ.md`, `DESIGN.md`, and `ARCHITECTURE.md` match the new
   ownership.

Do not collapse the two-pass pipeline as part of this split.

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

The Heap / VM / Compiler split is complete on `main`:

- `Compiler` owns the emit session.
- `Heap` owns objects, intern, allocation, and GC storage.
- `VM` owns execution roots and `globals`.
- Allocation and intern take `Heap*`. Compile takes `Heap*`.
- `FAQ.md` / `DESIGN.md` / `ARCHITECTURE.md` describe that ownership.

Typed clox remains a later layer.
