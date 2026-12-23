project(
  'clox-two',
  'c',
  version: '0.1.0',
  license: 'MIT',
  meson_version: '>=1.3.0',
  default_options: [
    'c_std=c23',
    'warning_level=3',
    'werror=true',
    'buildtype=debugoptimized',
  ],
)

cc = meson.get_compiler('c')

add_project_arguments(
  cc.get_supported_arguments([
    '-Wconversion',
    '-Wshadow',
    '-Wstrict-prototypes',
    '-Wmissing-prototypes',
    '-Wno-unused-parameter',
  ]),
  language: 'c',
)

clox_inc = include_directories('src')
test_inc = include_directories('src', 'tests')

clox_sources = files(
  'src/ast.c',
  'src/ast_alloc.c',
  'src/chunk.c',
  'src/compiler.c',
  'src/debug.c',
  'src/heap.c',
  'src/memory.c',
  'src/object.c',
  'src/parser.c',
  'src/resolve.c',
  'src/scanner.c',
  'src/table.c',
  'src/value.c',
  'src/vm.c',
)

clox_lib = static_library(
  'clox',
  clox_sources,
  include_directories: clox_inc,
)

clox = executable(
  'clox',
  'src/main.c',
  include_directories: clox_inc,
  link_with: clox_lib,
  install: true,
)

# --- unit tests ---
unit_tests = [
  'test_scanner',
  'test_value',
  'test_chunk',
  'test_table',
  'test_parser',
  'test_resolve',
  'test_vm_arith',
  'test_vm_errors',
  'test_vm_lang',
  'test_gc',
]

foreach name : unit_tests
  exe = executable(
    name,
    files('tests/unit/' + name + '.c'),
    include_directories: test_inc,
    link_with: clox_lib,
  )
  test(name, exe, suite: 'unit')
endforeach

# --- smoke tests ---
smoke_runner = find_program('tests/smoke/run_smoke.sh')
test(
  'smoke',
  smoke_runner,
  args: [clox.full_path(), meson.current_source_dir() / 'tests/smoke'],
  depends: [clox],
  suite: 'smoke',
)

cli_runner = find_program('tests/cli/run_cli.sh')
test(
  'cli',
  cli_runner,
  args: [clox.full_path()],
  depends: [clox],
  suite: 'cli',
)

# --- benchmarks (meson benchmark; not part of meson test) ---
bench_runner = executable(
  'bench_runner',
  files('bench/bench_runner.c'),
  include_directories: clox_inc,
  link_with: clox_lib,
)

bench_scripts = [
  'fib',
  'invocation',
  'method_call',
  'instantiate',
  'properties',
  'trees',
]

foreach name : bench_scripts
  benchmark(
    name,
    bench_runner,
    args: ['--repeat', '3', meson.current_source_dir() / 'bench' / (name + '.lox')],
    suite: 'bench',
    timeout: 120,
  )
endforeach
