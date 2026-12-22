#ifndef CLOX_PARSER_H
#define CLOX_PARSER_H

#include "ast.h"

// Parse source into an AST. Returns false on syntax error.
// *out must be zero-initialized, or previously released with
// ast_free_program. On success, *out owns the arena and the caller must
// free it with ast_free_program. On failure, parse already destroys the
// arena.
bool parse(const char* source, AstProgram* out);

#endif // CLOX_PARSER_H
