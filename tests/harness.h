#ifndef CLOX_TEST_HARNESS_H
#define CLOX_TEST_HARNESS_H

#include <stdbool.h>
#include <stdio.h>

static int g_failures = 0;

static inline void expect_true(bool cond, const char* label) {
  if (!cond) {
    fprintf(stderr, "FAIL %s\n", label);
    g_failures++;
  }
}

static inline int harness_result(const char* name) {
  if (g_failures != 0) {
    fprintf(stderr, "%s: %d failure(s)\n", name, g_failures);
    return 1;
  }
  printf("%s: ok\n", name);
  return 0;
}

#endif // CLOX_TEST_HARNESS_H
