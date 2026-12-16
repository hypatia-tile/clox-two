#!/usr/bin/env bash
# Format every C source that git reports as changed (staged, unstaged or
# untracked) with the flake's clang-format, the same one CI checks with.
#
# The Claude Code and Cursor hooks run this after an agent edits a file.
# It ignores the hook's stdin, so it works with any hook event or payload.
set -euo pipefail

root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
cd "$root"

[ -t 0 ] || cat >/dev/null

files=()
while IFS= read -r -d '' f; do
  [ -f "$f" ] && files+=("$f")
done < <(
  {
    git ls-files -z --modified --others --exclude-standard -- '*.c' '*.h'
    git diff -z --cached --name-only --diff-filter=d -- '*.c' '*.h'
  } | sort -zu
)
[ ${#files[@]} -gt 0 ] || exit 0

if [ -n "${IN_NIX_SHELL:-}" ] && command -v clang-format >/dev/null; then
  clang-format -i "${files[@]}"
elif command -v direnv >/dev/null && direnv exec "$root" true 2>/dev/null; then
  direnv exec "$root" clang-format -i "${files[@]}" 2>/dev/null
else
  nix develop "$root" --command clang-format -i "${files[@]}" >/dev/null
fi
