#!/usr/bin/env bash
# Tests for link_entry in install.sh, extracted by brace depth (not a copy).
set -u
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
extracted=$(mktemp)
awk '
    /^link_entry\(\) \{/ { print; depth=1; next }
    depth { print; if ($0 ~ /\{/) depth += gsub(/\{/, "{") - gsub(/\}/, "}"); if ($0 ~ /\}/) depth -= gsub(/\}/, "}"); if (depth == 0) exit }
' "$root/install.sh" > "$extracted"
grep -q '^link_entry() {' "$extracted" || { echo "FAIL: could not extract link_entry"; exit 1; }
source "$extracted"
rm -f "$extracted"

fail=0
check() { # name expected actual
    if [[ "$2" != "$3" ]]; then echo "FAIL $1: expected $2 got $3"; fail=1; else echo "PASS $1 (rc=$3)"; fi
}
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
src="$d/real"; echo x > "$src"

link_entry "$d/nope" "$d/link1" 2>"$d/err1"; check "missing source fails" 1 "$?"
[[ ! -L "$d/link1" ]] && echo "PASS missing: no link" || { echo "FAIL missing: link created"; fail=1; }
grep -q 'source is missing' "$d/err1" && echo "PASS missing: error message" || { echo "FAIL missing: no message"; fail=1; }

link_entry "$src" "$d/link2"; check "create link" 0 "$?"
[[ -L "$d/link2" && $(readlink "$d/link2") == "$src" ]] && echo "PASS create: correct target" || { echo "FAIL create"; fail=1; }

link_entry "$src" "$d/link2"; check "idempotent" 0 "$?"

echo y > "$d/occupied"; link_entry "$src" "$d/occupied" 2>/dev/null; check "occupied destination fails" 1 "$?"
exit $fail
