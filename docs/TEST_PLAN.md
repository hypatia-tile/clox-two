# Test plan

This plan lists what clox-two should check. How to run the suite is in
[TESTING.md](TESTING.md). Why the pipeline, arena, and bindings are
shaped this way is in [DESIGN.md](DESIGN.md),
[ARCHITECTURE.md](ARCHITECTURE.md), and [FAQ.md](FAQ.md). Lox semantics
follow the book; the viewpoints name the observations this tree checks.

The groups collect viewpoints that fail for the same reason. The last
section applies a test technique to each group. The suite does not yet
cover every viewpoint.

A viewpoint is one thing a test can observe. The list follows the
pipeline, then the driver.

## Scanner

- **S1.** Single-character tokens: `( ) { } , . - + ; / *`.
- **S2.** One-character and two-character forms of `!`, `=`, `<`, `>`.
- **S3.** Every keyword, and identifiers that only start like a keyword
  (`and` vs `android`, `or` vs `orchid`, `if` vs `iffy`).
- **S4.** Identifiers with letters, digits, and `_`. A leading digit is a
  number, not part of the identifier.
- **S5.** Integer literals and fractions. `123.45` is one number.
  `123.` stops before the dot. `.5` is a dot, then a number.
- **S6.** String literals, including a newline inside the quotes, and the
  line number after that newline.
- **S7.** An unterminated string is `TOKEN_ERROR`.
- **S8.** `//` comments run to the end of the line and are not tokens.
- **S9.** Spaces, tabs, `\r`, and `\n` are skipped. `\n` advances the line.
- **S10.** An unexpected character is `TOKEN_ERROR`.
- **S11.** The end of the source is `TOKEN_EOF`.
- **S12.** A token’s `line` matches the source line.

## Parser and AST

- **P1.** Each expression form: literal, grouping, unary, binary, logical,
  variable, assignment, call, get, set, `this`, `super`.
- **P2.** Each statement form: expression, `print`, block, `if`, `while`,
  `return`, `var`, `fun`, `class`.
- **P3.** `for` is a block around a `while`. An omitted condition becomes
  `true`. An omitted initializer or increment is absent. A `var`
  initializer is a `STMT_VAR` in that block.
- **P4.** Binary operators of the same precedence associate to the left.
  `*` binds tighter than `+`. Assignment associates to the right. See
  [ARCHITECTURE.md](ARCHITECTURE.md#pratt-parser).
- **P5.** `and` binds tighter than `or`. Comparison binds tighter than
  equality. Call and `.` bind tighter than unary. The precedence table
  is in [ARCHITECTURE.md](ARCHITECTURE.md#pratt-parser).
- **P6.** A class may omit the superclass. Methods are function nodes.
- **P7.** A successful parse returns a program the caller frees with
  `ast_free_program()`.
- **P8.** A failed parse returns false and leaves the program released.
- **P9.** Parse errors include a missing expression, a missing `;`, `)`,
  `}`, or property name, more than 255 arguments, and more than 255
  parameters.
- **P10.** An assignment to a non-target, such as `a + b = 1`, is a parse
  error.
- **P11.** After an error, the parser synchronizes and still reports
  failure for the program.
- **P12.** `parse()` requires a zero-initialized `AstProgram`, or one
  already released with `ast_free_program()`. See
  [FAQ.md](FAQ.md#why-must-astprogram-be-zero-initialized-before-parse).

## Arena

- **A1.** Each AST node and parse-time array comes from the program arena.
  Ownership is in [FAQ.md](FAQ.md#why-doesnt-the-ast-use-the-gc-allocator).
- **A2.** Every allocation is aligned to `alignof(max_align_t)`.
- **A3.** A request that does not fit in the current chunk starts another
  chunk. Earlier pointers stay valid.
- **A4.** One allocation larger than the default chunk size succeeds.
- **A5.** Growing an array copies the old elements into the new block.
- **A6.** `ast_free_program()` releases every chunk. A later `parse()`
  into the same `AstProgram` succeeds.

## Resolve

- **R1.** A local use is `RESOLVE_LOCAL` with the slot resolve assigned.
  Slot 0 is reserved in every scope, so the first user local is slot 1.
  In a function or method, slot 0 is the callee or receiver. See
  [FAQ.md](FAQ.md#why-is-an-unbound-local-slot--1-instead-of-0).
- **R2.** A global use is `RESOLVE_GLOBAL`, and `index` is
  `RESOLVE_INDEX_NONE`.
- **R3.** A use of an enclosing local is `RESOLVE_UPVALUE`. The index
  matches that function’s upvalue table.
- **R4.** Before resolve, declaration and parameter bindings are
  `LOCAL_SLOT_NONE`. Unused `param_bindings` stay `LOCAL_SLOT_NONE`.
- **R5.** A local used and then captured by a later nested function is
  marked captured on the declaration binding.
- **R6.** A local that no nested function captures stays uncaptured.
- **R7.** A local function that calls its own name is captured.
- **R8.** Two nested functions capture the same local through their own
  upvalue tables. A closure can capture an enclosing upvalue, not only a
  local.
- **R9.** `this` resolves to slot 0 of the method. `super` resolves to
  the synthetic `super` local of the subclass.
- **R10.** A subclass marks the synthetic `super` binding captured even
  when no method mentions `super`.
- **R11.** Reading a local in its own initializer is an error.
- **R12.** Declaring the same name twice in one local scope is an error.
- **R13.** `return` at the top level is an error. `return` with a value
  inside `init` is an error. `return;` inside `init` is allowed.
- **R14.** `this` outside a class is an error. `super` outside a class,
  or in a class with no superclass, is an error.
- **R15.** A class that names itself as its superclass is an error.
- **R16.** A function scope holds 256 locals, including slot 0, and 256
  upvalues. One more of either is an error.

## Emit and compile limits

- **E1.** Leaving a scope emits `OP_CLOSE_UPVALUE` for a captured local
  and `OP_POP` for an uncaptured local. Resolve owns that flag; see
  [DESIGN.md](DESIGN.md#why-two-passes).
- **E2.** `obj.method(args)` emits `OP_INVOKE`. `super.method(args)`
  emits `OP_SUPER_INVOKE`. Any other call emits `OP_CALL`.
- **E3.** A method or a bound method called through `OP_GET_PROPERTY`
  still receives the instance as `this`.
- **E4.** `init` returns the receiver when the body does not return a
  value. Any other function returns `nil`.
- **E5.** One chunk holds 256 constants. A 257th constant is an error.
- **E6.** A jump or loop farther than 65535 bytes is an error.

## Values and expressions

- **V1.** `+` adds two numbers or concatenates two strings. Any other
  pair is a runtime error.
- **V2.** `-`, `*`, `/`, and the comparisons require numbers.
- **V3.** Unary `-` requires a number. Unary `!` uses truthiness.
- **V4.** `nil` and `false` are falsey. Every other value, including `0`
  and `""`, is truthy.
- **V5.** `==` is true only for the same type and the same value.
  Interned strings with the same contents are equal. `nil` equals only
  `nil`.
- **V6.** `!=`, `>=`, and `<=` match `!`, `<`, and `>` combined with
  `==` as the book defines them.
- **V7.** `and` and `or` return the deciding operand and do not evaluate
  the other operand when the left side decides the result.
- **V8.** `print` writes `nil`, `true`, `false`, a number, a string, a
  function, a class, an instance, and a native, each followed by a
  newline.
- **V9.** `clock()` returns a number.

## Statements, functions, and closures

- **F1.** `var name;` defines the name as `nil`. Assignment updates a
  local, an upvalue, or a global.
- **F2.** A block hides an outer local of the same name and restores the
  outer binding afterward.
- **F3.** `if` runs the `then` branch or the `else` branch. `if` without
  `else` skips the body when the condition is falsey.
- **F4.** `while` repeats while the condition is truthy.
- **F5.** `for` runs the initializer once, then the condition, body, and
  increment. A `var` declared in the `for` is not visible after the loop.
- **F6.** A function returns the `return` value, or `nil` if the body
  ends without `return`.
- **F7.** A call must pass exactly the declared number of arguments.
- **F8.** Recursion keeps each call’s locals separate.
- **F9.** A closure reads and writes the local it captured. Two calls
  that create closures get separate captured locals.
- **F10.** Two closures can share one captured local. An assignment
  through one closure is visible to the other.
- **F11.** A closure that escapes its scope still reads the captured
  value after that scope ends. A later assignment updates the closed
  value.
- **F12.** An escaped local function can still call itself by name.
- **F13.** Assigning to an undeclared global is a runtime error.
- **F14.** More than 64 call frames is a runtime error.

## Classes

- **C1.** A class call creates an instance. With `init`, the arguments
  go to `init`. Without `init`, any argument is a runtime error.
- **C2.** `init` returns the instance, including an explicit `return;`.
- **C3.** A field set on an instance can be read back. A missing field
  or method is a runtime error.
- **C4.** A method call binds `this` to the instance.
- **C5.** Reading a method without calling it yields a bound method.
  Calling that value later still uses the original instance.
- **C6.** A subclass inherits methods it does not override. An override
  replaces the inherited method.
- **C7.** `super.method` calls the superclass method with the subclass
  instance as `this`.
- **C8.** The superclass expression must evaluate to a class.
- **C9.** Property access on a value that is not an instance is a
  runtime error.

## Runtime failures

- **X1.** Reading an undefined global is a runtime error.
- **X2.** Calling a value that is not a function or class is a runtime
  error.
- **X3.** A runtime error prints a message and a stack trace with line
  numbers.
- **X4.** After a runtime error, the same `VM` can run another program.

## Heap, GC, and tables

- **H1.** `table_set` inserts and updates. `table_get` finds a present
  key. `table_delete` removes a key.
- **H2.** The table grows past its load factor and still finds earlier
  keys.
- **H3.** A deleted key leaves a tombstone. A later insert can reuse
  that slot, and a probe still finds keys stored after the tombstone.
- **H4.** Equal string contents intern to one `ObjString`.
- **H5.** Collection keeps objects reachable from the stack, frames,
  globals, open upvalues, closed upvalues, class methods, instance
  fields, and `init`.
- **H6.** Collection keeps constants and interned strings that compile
  still needs.
- **H7.** Collection frees unreachable objects and drops unreachable
  interned strings.
- **H8.** Chunk writes grow the code, line, and constant arrays and keep
  earlier bytes.

## Driver

- **D1.** `clox path` runs the file and exits 0 on success.
- **D2.** A compile error exits 65. A runtime error exits 70.
- **D3.** A missing file exits 74. Any argument count other than 0 or 1
  exits 64.
- **D4.** The REPL keeps globals from one line to the next on the same
  `VM`.
- **D5.** Smoke tests compare stdout and require a zero exit. Unit
  error tests check `InterpretResult`. Benchmarks are not part of
  `meson test`. See [TESTING.md](TESTING.md).

## Groups

Each group is one reason a test fails. A viewpoint belongs to the group
whose observation would catch that failure. Viewpoints stay listed above
under their pipeline stage.

| Group | What a failure means | Viewpoints |
| --- | --- | --- |
| **G1. Tokens** | The scanner produced the wrong token, lexeme, line, or error token. | S1–S12 |
| **G2. AST shape** | The parser built the wrong node, child order, precedence, or `for` expansion. | P1–P6 |
| **G3. Parse result** | `parse()` accepted bad source, rejected good source, or left the program unusable. | P7–P12 |
| **G4. Arena lifetime** | An AST allocation was misaligned, lost, or freed too early. | A1–A6 |
| **G5. Bindings** | Resolve wrote the wrong kind, slot, upvalue, or capture flag. | R1–R10 |
| **G6. Resolve errors** | Resolve accepted a program the language rejects, or rejected a valid one. | R11–R16 |
| **G7. Emitted control** | Emit chose the wrong close, call, or return, or missed a chunk limit. | E1–E6 |
| **G8. Expression values** | An operator, truthiness rule, or printed value was wrong. | V1–V9 |
| **G9. Scope and control flow** | A binding, branch, or loop ran in the wrong scope or the wrong order. | F1–F5 |
| **G10. Calls and closures** | A call, return, capture, or close kept the wrong value. | F6–F14 |
| **G11. Objects** | A class, instance, method, field, or superclass behaved incorrectly. | C1–C9 |
| **G12. Runtime failure** | The VM continued after an error, or the error left the VM unusable. | X1–X4 |
| **G13. Tables and chunks** | A table, intern entry, or chunk array lost or misplaced an entry. | H1–H4, H8 |
| **G14. Collection** | GC freed a live object or kept an unreachable one. | H5–H7 |
| **G15. Driver** | The process exit code, REPL state, or test harness disagreed with the run. | D1–D5 |

G5 and G7 are the resolve-to-emit contract: resolve records the binding
and the capture flag, and emit reads them. A wrong flag can still print
the right value until a closure escapes, so G5 is checked on the AST and
G10 is checked by running the program.

G3 and G6 both reject source, at different passes. A parse error must
not reach resolve. A resolve error must not reach the VM.

G14 depends on G13. A table or intern bug can look like a GC bug, so
table cases run without collection first.

## Techniques

Each group uses the technique that matches its inputs. Cases below are
the ones the technique produces. A case already covered by the current
suite stays in the plan so a later change can see the intended check.
Harness choice follows [TESTING.md](TESTING.md): unit tests for module
results and error status, smoke tests for stable stdout.

### Equivalence partitions

Use partitions when the input falls into a few classes and every member
of a class should behave the same way.

**G1. Tokens.** One case per class: single-character punctuation, a
two-character operator and its one-character prefix, each keyword, an
identifier that only starts like a keyword, an identifier with a digit
and `_`, an integer, a fraction, a string, a newline inside a string, a
`//` comment, each kind of whitespace, an unexpected character, an
unterminated string, and EOF. Assert the token type, the lexeme, and the
line. This belongs in `test_scanner`.

**G2. AST shape.** One parse per expression form and per statement form.
Add `a + b + c` for left association, `1 + 2 * 3` for precedence,
`a = b = 1` for right-associative assignment, and one `for` with every
clause present plus one `for` with each clause omitted. Assert node
types and child links in `test_parser`.

**G8. Expression values.** Partition `+` into number-number,
string-string, and mixed. Partition equality into same number, different
number, same string contents, `nil` with `nil`, `true` with `false`, and
different types. Partition truthiness into `nil`, `false`, `true`, `0`,
and `""`. Partition `print` by value kind. Run these as smoke scripts so
stdout is the oracle. `test_value` keeps the direct `values_equal`
checks, including one interned string pair.

**G11. Objects.** Partition a class call into “has `init`” and “no
`init`”. Partition property access into field, method, bound method
called later, missing name, and receiver that is not an instance.
Partition inheritance into inherited method, override, and `super`.
Smoke scripts cover the happy paths. `test_vm_errors` covers the
runtime failures.

### Boundary values

Use boundaries when a limit is a count, a size, or a reserved slot.

| Limit | On the boundary | Just past the boundary | Group |
| --- | --- | --- | --- |
| Call arguments | 255 arguments parse | 256 arguments are a parse error | G3 |
| Parameters | 255 parameters parse | 256 parameters are a parse error | G3 |
| Locals in one function | 256 locals, including slot 0, resolve | a 257th local is a resolve error | G6 |
| Upvalues in one function | 256 upvalues resolve | a 257th upvalue is a resolve error | G6 |
| Constants in one chunk | 256 constants emit | a 257th constant is a compile error | G7 |
| Jump distance | a jump of 65535 bytes emits | one byte farther is a compile error | G7 |
| Call frames | 64 frames, including the script, run | a 65th frame is a runtime error | G10 |
| Local slot | slot 0 is reserved; the first user local is slot 1 | a global use does not use a local slot | G5 |
| Arena chunk | an allocation that fills the chunk stays in it | the next allocation starts a new chunk, and a request larger than the chunk succeeds | G4 |
| Table load | inserts stay reachable up to the load factor | the insert that grows the table still finds earlier keys | G13 |

The 255 and 256 programs are large. Generate the source in the unit
test rather than checking in a long `.lox` file. Jump and frame limits
can use a generated loop or a recursive function.

### Decision tables

Use a decision table when the result depends on a combination of
conditions.

**G3 and G6. Rejection.** Columns are the pass that should reject the
program.

| Condition | Parse | Resolve | Runs |
| --- | --- | --- | --- |
| Source is a valid program | accept | accept | yes |
| Syntax is incomplete | reject | not reached | no |
| Assignment target is invalid | reject | not reached | no |
| Local read in its own initializer | accept | reject | no |
| Duplicate local in one scope | accept | reject | no |
| `return` at top level | accept | reject | no |
| Value `return` in `init` | accept | reject | no |
| `this` outside a class | accept | reject | no |
| `super` with no superclass | accept | reject | no |
| Class inherits from itself | accept | reject | no |

Assert `parse()` or `resolve()` directly where the test links those
modules. `test_vm_errors` asserts `INTERPRET_COMPILE_ERROR` for the
same programs.

**G5. Name binding.** Columns are the scope that owns the name.

| Use | Kind | Extra check |
| --- | --- | --- |
| Name declared in the current function or block | `RESOLVE_LOCAL` | slot matches the declaration |
| Name declared in an enclosing function | `RESOLVE_UPVALUE` | upvalue index and `is_local` |
| Name declared in a function outside that | `RESOLVE_UPVALUE` | the upvalue refers to an enclosing upvalue |
| Name not declared locally | `RESOLVE_GLOBAL` | `index` is `RESOLVE_INDEX_NONE` |
| `this` in a method | `RESOLVE_LOCAL` | slot 0 |
| `super` in a subclass method | upvalue of the synthetic local | the subclass binding is captured |

Assert these on the AST in `test_resolve`. Include a local that is used
before a nested function captures it, and a subclass whose methods never
mention `super`.

**G7. Scope exit and calls.**

| Situation | Emit |
| --- | --- |
| Local captured by a nested function | `OP_CLOSE_UPVALUE` |
| Local not captured | `OP_POP` |
| Unused `super` local of a subclass | `OP_CLOSE_UPVALUE` |
| `obj.method(args)` | `OP_INVOKE` |
| `super.method(args)` | `OP_SUPER_INVOKE` |
| Bound method or function call | `OP_CALL` |
| `init` reaches the end of the body | return slot 0 |
| Other function reaches the end of the body | return `nil` |

The suite does not disassemble chunks. The intended checks are the
observable results: an escaped closure still sees the closed value,
`obj.method()` binds `this`, and a planned case
`var m = obj.method; m()` binds the same instance. The current method
tests call `obj.method()` directly and do not extract the bound method.

**G8. `+` and comparison.** The `+` table has number, string, and other
on each side. Only number-number and string-string succeed. Comparison
succeeds only for two numbers. Mixed operands are
`INTERPRET_RUNTIME_ERROR`.

**G12. Runtime failure.** One row per failure already named in X1–X3
and in the object and call groups: undefined global, assignment to an
undefined global, wrong arity, call of a non-callable, missing
property, property access on a non-instance, non-class superclass,
stack overflow, and a numeric operator on a non-number. Assert
`INTERPRET_RUNTIME_ERROR`. One case then runs a valid program on the
same `VM` (X4).

### State transitions

Use states when the same input means different things before and after
an event.

**G4. Arena.** `AstProgram` starts zeroed. `parse()` initializes the
arena. Success leaves the arena owned by the program.
`ast_free_program()` returns it to the released state. A failed parse
also releases it. From the released state, `parse()` may run again.
From the owned state, a second `parse()` without a free is outside the
contract in [FAQ](FAQ.md#why-must-astprogram-be-zero-initialized-before-parse).
The unit test covers zeroed → parsed → freed → parsed, and failed →
parsed.

**G9 and G10. Bindings and upvalues.** A local is declared, then
defined, then read. A read between declare and define is the
self-initializer error. A captured local is open while its frame lives,
then closed when the scope or the call ends. After the close, a read
and a write use the closed value. Cover these orders:

1. Declare, define, read.
2. Declare, read in the initializer, expect a compile error.
3. Capture, leave the scope, read the closed value.
4. Capture, leave the scope, assign, read the new value from another
   closure that shares the upvalue.
5. Call a function twice and observe two separate captured locals.

**G14. Collection.** An object is allocated, made reachable from one
root class, then the root is dropped. Roots to exercise separately:
stack slot, global, call frame, open upvalue, closed upvalue, method
table, instance field, and a compile-time temporary. After
`collect_garbage()`, the reachable object still works and a dropped
temporary string can be interned again. `test_table` stays free of
forced collection. A new unit test calls `collect_garbage()` directly
so the case does not depend on the 1 MiB threshold.

**G15. Process and REPL.** The process starts, then runs a file, a
compile error, a runtime error, a missing path, or a bad argument
count, and exits with the code in D1–D3. The REPL starts a `VM`, runs
one line that defines a global, then runs a second line that reads it.
A shell test around `clox` covers exit codes. A unit test that calls
`interpret()` twice on one `VM` covers D4 and X4.

### Scenarios

Use a short scenario when the interesting result is a sequence of
happy-path steps. Keep one smoke script per scenario, with the printed
lines as the oracle.

- Arithmetic and grouping, already in `arith.lox`.
- Variables, blocks, and a hidden outer name (F2).
- `if` with and without `else`, `while`, and a `for` whose variable is
  printed after the loop (F3–F5).
- Functions, recursion, and a bare `return` (F6, F8).
- A closure that increments a captured local, two factories with
  separate locals, and two closures that share one local (F9, F10).
- An escaped recursive local function, already in `closures.lox`.
- A class with fields, `init`, a method, and a bound method called
  later (C1–C5).
- A subclass that inherits one method, overrides another, and calls
  `super` (C6, C7).

`test_vm_arith` and `test_vm_lang` may keep status-only checks. A
scenario whose point is the printed value belongs in smoke, where
stdout is compared.

### What stays out of `meson test`

Benchmarks stay on `meson test --benchmark`. Out-of-memory exits,
`DEBUG_PRINT_CODE`, and `DEBUG_TRACE_EXECUTION` stay manual. The jump
and constant limits are in `meson test` only if the unit test can build
the source in memory; otherwise they stay manual and the plan keeps the
boundary row.
