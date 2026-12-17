#ifndef CLOX_RESOLVE_H
#define CLOX_RESOLVE_H

#include "ast.h"

// Annotate the AST with local / upvalue / global binding info and
// whether each local is captured. Returns false if resolve-time
// errors were reported.
bool resolve(AstProgram* program);

#endif // CLOX_RESOLVE_H
