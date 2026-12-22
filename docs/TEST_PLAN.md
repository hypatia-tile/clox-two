# Test plan

This plan lists what clox-two should check. How to run the current suite
is in [TESTING.md](TESTING.md). The groups below collect viewpoints that
fail for the same reason. Implementation of the missing cases is
separate work.

A viewpoint is one thing a test can observe. The list follows the
pipeline, then the driver. It includes behavior the suite already checks
and behavior it does not.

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
  `*` binds tighter than `+`. Assignment associates to the right.
- **P5.** `and` binds tighter than `or`. Comparison binds tighter than
  equality. Call and `.` bind tighter than unary.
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
  already released with `ast_free_program()`.

## Arena

- **A1.** Each AST node and parse-time array comes from the program arena.
- **A2.** Every allocation is aligned to `alignof(max_align_t)`.
- **A3.** A request that does not fit in the current chunk starts another
  chunk. Earlier pointers stay valid.
- **A4.** One allocation larger than the default chunk size succeeds.
- **A5.** Growing an array copies the old elements into the new block.
- **A6.** `ast_free_program()` releases every chunk. A later `parse()`
  into the same `AstProgram` succeeds.

## Resolve

- **R1.** A local use is `RESOLVE_LOCAL` with the slot resolve assigned.
  Slot 0 is the callee or receiver, so the first local in a function is
  slot 1. A top-level block has no slot 0.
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
- **R16.** More than 255 locals in one function, or more than 255
  upvalues, is an error.

## Emit and compile limits

- **E1.** Leaving a scope emits `OP_CLOSE_UPVALUE` for a captured local
  and `OP_POP` for an uncaptured local.
- **E2.** `obj.method(args)` emits `OP_INVOKE`. `super.method(args)`
  emits `OP_SUPER_INVOKE`. Any other call emits `OP_CALL`.
- **E3.** A method or a bound method called through `OP_GET_PROPERTY`
  still receives the instance as `this`.
- **E4.** `init` returns the receiver when the body does not return a
  value. Any other function returns `nil`.
- **E5.** More than 255 constants in one chunk is an error.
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
  `meson test`.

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
