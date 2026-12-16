#ifndef CLOX_PARSER_H
#define CLOX_PARSER_H

#include "ast.h"

// Parse source into an AST. Returns false on syntax error.
// On success, *out is a heap program the caller must free with
// ast_free_program.
bool parse(const char* source, AstProgram* out);

#endif // CLOX_PARSER_H
