#!/usr/bin/env bash
# Check clox exit codes for a file run, compile error, runtime error,
# missing file, and bad usage.
set -euo pipefail

CLOX="${1:?clox binary}"
DIR=$(mktemp -d)
trap 'rm -rf "$DIR"' EXIT

cat >"$DIR/ok.lox" <<'EOF'
print 1;
EOF
cat >"$DIR/compile.lox" <<'EOF'
print (;
EOF
cat >"$DIR/runtime.lox" <<'EOF'
print missing;
EOF

set +e
"$CLOX" "$DIR/ok.lox" >"$DIR/ok.out"
ok_status=$?
"$CLOX" "$DIR/compile.lox" >/dev/null 2>"$DIR/compile.err"
compile_status=$?
"$CLOX" "$DIR/runtime.lox" >/dev/null 2>"$DIR/runtime.err"
runtime_status=$?
"$CLOX" "$DIR/missing.lox" >/dev/null 2>"$DIR/missing.err"
missing_status=$?
"$CLOX" a b >/dev/null 2>"$DIR/usage.err"
usage_status=$?
set -e

failed=0
if [[ $ok_status -ne 0 || "$(cat "$DIR/ok.out")" != "1" ]]; then
  echo "FAIL file run" >&2
  failed=1
fi
if [[ $compile_status -ne 65 ]]; then
  echo "FAIL compile exit $compile_status" >&2
  failed=1
fi
if [[ $runtime_status -ne 70 ]]; then
  echo "FAIL runtime exit $runtime_status" >&2
  failed=1
fi
if [[ $missing_status -ne 74 ]]; then
  echo "FAIL missing file exit $missing_status" >&2
  failed=1
fi
if [[ $usage_status -ne 64 ]]; then
  echo "FAIL usage exit $usage_status" >&2
  failed=1
fi

exit "$failed"
