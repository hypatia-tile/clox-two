#include "vm.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

// In-process timing of interpret() — excludes process spawn.
// Usage: bench_runner [--repeat N] path.lox
// Prints CSV on stdout: name,seconds,status  (and a *_median line).
// VM print output is discarded during timed runs.

static char* read_file(const char* path) {
  FILE* file = fopen(path, "rb");
  if (file == nullptr) {
    fprintf(stderr, "Could not open \"%s\".\n", path);
    exit(74);
  }
  fseek(file, 0L, SEEK_END);
  size_t size = (size_t)ftell(file);
  rewind(file);
  char* buffer = (char*)malloc(size + 1);
  if (buffer == nullptr) {
    exit(74);
  }
  size_t n = fread(buffer, 1, size, file);
  buffer[n] = '\0';
  fclose(file);
  return buffer;
}

static const char* base_name(const char* path) {
  const char* slash = strrchr(path, '/');
  return slash != nullptr ? slash + 1 : path;
}

static int cmp_double(const void* a, const void* b) {
  double da = *(const double*)a;
  double db = *(const double*)b;
  return (da > db) - (da < db);
}

static void silence_stdout(int* saved_fd) {
  fflush(stdout);
  *saved_fd = dup(STDOUT_FILENO);
  int null_fd = open("/dev/null", O_WRONLY);
  if (*saved_fd < 0 || null_fd < 0) {
    fprintf(stderr, "bench_runner: could not silence stdout\n");
    exit(74);
  }
  dup2(null_fd, STDOUT_FILENO);
  close(null_fd);
}

static void restore_stdout(int saved_fd) {
  fflush(stdout);
  dup2(saved_fd, STDOUT_FILENO);
  close(saved_fd);
}

int main(int argc, char* argv[]) {
  int repeat = 3;
  int argi = 1;
  if (argi < argc && strcmp(argv[argi], "--repeat") == 0) {
    if (argi + 1 >= argc) {
      fprintf(stderr, "Usage: bench_runner [--repeat N] path.lox\n");
      return 64;
    }
    repeat = atoi(argv[argi + 1]);
    if (repeat < 1) {
      repeat = 1;
    }
    argi += 2;
  }
  if (argi >= argc) {
    fprintf(stderr, "Usage: bench_runner [--repeat N] path.lox\n");
    return 64;
  }

  const char* path = argv[argi];
  char* source = read_file(path);
  const char* name = base_name(path);

  double* samples = (double*)malloc(sizeof(double) * (size_t)repeat);
  if (samples == nullptr) {
    exit(74);
  }

  int saved_fd;
  silence_stdout(&saved_fd);

  // Warmup (not reported).
  {
    VM warm;
    init_vm(&warm);
    interpret(&warm, source);
    free_vm(&warm);
  }

  InterpretResult last_status = INTERPRET_OK;
  for (int i = 0; i < repeat; i++) {
    VM vm;
    init_vm(&vm);
    clock_t start = clock();
    last_status = interpret(&vm, source);
    clock_t end = clock();
    free_vm(&vm);

    samples[i] = (double)(end - start) / (double)CLOCKS_PER_SEC;
    if (last_status != INTERPRET_OK) {
      break;
    }
  }

  restore_stdout(saved_fd);

  if (last_status != INTERPRET_OK) {
    fprintf(stderr, "bench_runner: %s failed with status %d\n", name,
            (int)last_status);
    free(samples);
    free(source);
    return last_status == INTERPRET_COMPILE_ERROR ? 65 : 70;
  }

  for (int i = 0; i < repeat; i++) {
    printf("%s,%.6f,0\n", name, samples[i]);
  }
  qsort(samples, (size_t)repeat, sizeof(double), cmp_double);
  printf("%s_median,%.6f,0\n", name, samples[repeat / 2]);

  free(samples);
  free(source);
  return 0;
}
