#include <stdio.h>
#include <string.h>

#include "scanner.h"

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
  if ((size_t)token.length != len || memcmp(token.start, lexeme, len) != 0) {
    fprintf(stderr, "FAIL %s: expected lexeme '%s', got '%.*s'\n", label,
            lexeme, token.length, token.start);
    failures++;
  }
}

static void expect_line(Token token, int line, const char* label) {
  if (token.line != line) {
    fprintf(stderr, "FAIL %s: expected line %d, got %d\n", label, line,
            token.line);
    failures++;
  }
}

static Token scan(Scanner* scanner, const char* source) {
  init_scanner(scanner, source);
  return scan_token(scanner);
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

  init_scanner(&scanner, "(){},.-+;/*");
  expect_type(scan_token(&scanner), TOKEN_LEFT_PAREN, "left paren");
  expect_type(scan_token(&scanner), TOKEN_RIGHT_PAREN, "right paren");
  expect_type(scan_token(&scanner), TOKEN_LEFT_BRACE, "left brace");
  expect_type(scan_token(&scanner), TOKEN_RIGHT_BRACE, "right brace");
  expect_type(scan_token(&scanner), TOKEN_COMMA, "comma");
  expect_type(scan_token(&scanner), TOKEN_DOT, "dot");
  expect_type(scan_token(&scanner), TOKEN_MINUS, "minus");
  expect_type(scan_token(&scanner), TOKEN_PLUS, "plus punct");
  expect_type(scan_token(&scanner), TOKEN_SEMICOLON, "semicolon");
  expect_type(scan_token(&scanner), TOKEN_SLASH, "slash");
  expect_type(scan_token(&scanner), TOKEN_STAR, "star");

  init_scanner(&scanner, "! != = == < <= > >=");
  expect_type(scan_token(&scanner), TOKEN_BANG, "bang");
  expect_type(scan_token(&scanner), TOKEN_BANG_EQUAL, "bang equal");
  expect_type(scan_token(&scanner), TOKEN_EQUAL, "equal");
  expect_type(scan_token(&scanner), TOKEN_EQUAL_EQUAL, "equal equal");
  expect_type(scan_token(&scanner), TOKEN_LESS, "less");
  expect_type(scan_token(&scanner), TOKEN_LESS_EQUAL, "less equal");
  expect_type(scan_token(&scanner), TOKEN_GREATER, "greater");
  expect_type(scan_token(&scanner), TOKEN_GREATER_EQUAL, "greater equal");

  init_scanner(&scanner,
               "and class else false for fun if nil or print return super this "
               "true var while");
  expect_type(scan_token(&scanner), TOKEN_AND, "and");
  expect_type(scan_token(&scanner), TOKEN_CLASS, "class");
  expect_type(scan_token(&scanner), TOKEN_ELSE, "else");
  expect_type(scan_token(&scanner), TOKEN_FALSE, "false");
  expect_type(scan_token(&scanner), TOKEN_FOR, "for");
  expect_type(scan_token(&scanner), TOKEN_FUN, "fun");
  expect_type(scan_token(&scanner), TOKEN_IF, "if");
  expect_type(scan_token(&scanner), TOKEN_NIL, "nil");
  expect_type(scan_token(&scanner), TOKEN_OR, "or");
  expect_type(scan_token(&scanner), TOKEN_PRINT, "print keyword");
  expect_type(scan_token(&scanner), TOKEN_RETURN, "return");
  expect_type(scan_token(&scanner), TOKEN_SUPER, "super");
  expect_type(scan_token(&scanner), TOKEN_THIS, "this");
  expect_type(scan_token(&scanner), TOKEN_TRUE, "true");
  expect_type(scan_token(&scanner), TOKEN_VAR, "var");
  expect_type(scan_token(&scanner), TOKEN_WHILE, "while");

  init_scanner(&scanner, "android orchid iffy andy _name name1");
  expect_type(scan_token(&scanner), TOKEN_IDENTIFIER, "android");
  expect_type(scan_token(&scanner), TOKEN_IDENTIFIER, "orchid");
  expect_type(scan_token(&scanner), TOKEN_IDENTIFIER, "iffy");
  expect_type(scan_token(&scanner), TOKEN_IDENTIFIER, "andy");
  expect_type(scan_token(&scanner), TOKEN_IDENTIFIER, "underscore");
  expect_type(scan_token(&scanner), TOKEN_IDENTIFIER, "digit suffix");

  init_scanner(&scanner, "123 123.45 123. .5");
  Token integer = scan_token(&scanner);
  expect_type(integer, TOKEN_NUMBER, "integer");
  expect_lexeme(integer, "123", "integer lexeme");
  Token fraction = scan_token(&scanner);
  expect_type(fraction, TOKEN_NUMBER, "fraction");
  expect_lexeme(fraction, "123.45", "fraction lexeme");
  Token trailing = scan_token(&scanner);
  expect_type(trailing, TOKEN_NUMBER, "trailing dot number");
  expect_lexeme(trailing, "123", "trailing dot stops");
  expect_type(scan_token(&scanner), TOKEN_DOT, "dot after trailing");
  expect_type(scan_token(&scanner), TOKEN_DOT, "leading dot");
  Token half = scan_token(&scanner);
  expect_type(half, TOKEN_NUMBER, "number after leading dot");
  expect_lexeme(half, "5", "leading dot number");

  init_scanner(&scanner, "\"hi\"");
  Token str = scan_token(&scanner);
  expect_type(str, TOKEN_STRING, "string");
  expect_lexeme(str, "\"hi\"", "string lexeme");

  init_scanner(&scanner, "\"a\nb\"\nnext");
  Token multiline = scan_token(&scanner);
  expect_type(multiline, TOKEN_STRING, "multiline string");
  expect_line(multiline, 2, "multiline token line is the closing line");
  Token next = scan_token(&scanner);
  expect_type(next, TOKEN_IDENTIFIER, "token after multiline");
  expect_line(next, 3, "line after multiline newline");

  Token unterminated = scan(&scanner, "\"open");
  expect_type(unterminated, TOKEN_ERROR, "unterminated string");
  expect_lexeme(unterminated, "Unterminated string.", "unterminated message");

  init_scanner(&scanner, "1 // comment\n2");
  expect_type(scan_token(&scanner), TOKEN_NUMBER, "before comment");
  Token after_comment = scan_token(&scanner);
  expect_type(after_comment, TOKEN_NUMBER, "after comment");
  expect_lexeme(after_comment, "2", "comment skipped");
  expect_line(after_comment, 2, "comment newline");

  init_scanner(&scanner, " \t\r\n1");
  Token spaced = scan_token(&scanner);
  expect_type(spaced, TOKEN_NUMBER, "whitespace skipped");
  expect_line(spaced, 2, "newline advances line");

  Token unexpected = scan(&scanner, "@");
  expect_type(unexpected, TOKEN_ERROR, "unexpected character");
  expect_lexeme(unexpected, "Unexpected character.", "unexpected message");

  Token eof = scan(&scanner, "");
  expect_type(eof, TOKEN_EOF, "empty source eof");

  if (failures != 0) {
    fprintf(stderr, "%d scanner test(s) failed\n", failures);
    return 1;
  }
  printf("test_scanner: ok\n");
  return 0;
}
