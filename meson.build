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

# Extra warnings that stay useful for learners without being noisy.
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

clox_sources = files(
  'src/ast.c',
  'src/ast_alloc.c',
  'src/chunk.c',
  'src/compiler.c',
  'src/debug.c',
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

# --- unit tests (each file is a small standalone harness) ---
unit_tests = [
  'test_scanner',
  'test_value',
  'test_chunk',
  'test_parser',
  'test_resolve',
  'test_vm_arith',
]

foreach name : unit_tests
  exe = executable(
    name,
    files('tests/unit/' + name + '.c'),
    include_directories: clox_inc,
    link_with: clox_lib,
  )
  test(name, exe, suite: 'unit')
endforeach

# --- smoke tests (run sample Lox scripts) ---
smoke_runner = find_program('tests/smoke/run_smoke.sh')
test(
  'smoke',
  smoke_runner,
  args: [clox.full_path(), meson.current_source_dir() / 'tests/smoke'],
  depends: [clox],
  suite: 'smoke',
)