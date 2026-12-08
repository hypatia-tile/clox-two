#include "scanner.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect_type(Token token, TokenType type, const char* label) {
  if (token.type != type) {
    fprintf(stderr, "FAIL %s: expected type %d, got %d\n", label, type,
            token.type);
    failures++;
  }
}

static void expect_lexeme(Token token, const char* lexeme, const char* label) {
  size_t len = strlen(lexeme);
  if ((size_t)token.length != len ||
      memcmp(token.start, lexeme, len) != 0) {
    fprintf(stderr, "FAIL %s: expected lexeme '%s', got '%.*s'\n", label,
            lexeme, token.length, token.start);
    failures++;
  }
}

int main(void) {
  Scanner scanner;

  init_scanner(&scanner, "print 1 + 2;");
  expect_type(scan_token(&scanner), TOKEN_PRINT, "print");
  Token number = scan_token(&scanner);
  expect_type(number, TOKEN_NUMBER, "number");
  expect_lexeme(number, "1", "number lexeme");
  expect_type(scan_token(&scanner), TOKEN_PLUS, "plus");
  expect_type(scan_token(&scanner), TOKEN_NUMBER, "two");
  expect_type(scan_token(&scanner), TOKEN_SEMICOLON, "semi");
  expect_type(scan_token(&scanner), TOKEN_EOF, "eof");

  init_scanner(&scanner, "\"hi\"");
  Token str = scan_token(&scanner);
  expect_type(str, TOKEN_STRING, "string");
  expect_lexeme(str, "\"hi\"", "string lexeme");

  init_scanner(&scanner, "fun class var");
  expect_type(scan_token(&scanner), TOKEN_FUN, "fun");
  expect_type(scan_token(&scanner), TOKEN_CLASS, "class");
  expect_type(scan_token(&scanner), TOKEN_VAR, "var");

  if (failures != 0) {
    fprintf(stderr, "%d scanner test(s) failed\n", failures);
    return 1;
  }
  printf("test_scanner: ok\n");
  return 0;
}
