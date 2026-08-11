#!/usr/bin/env bash
# WP0.1 spike — run Qt4's moc over every Q_OBJECT header in lib+gui and classify failures.
# Usage: QT4_MOC=/path/to/moc ./moc4-sweep.sh [output-dir]
set -euo pipefail

MOC="${QT4_MOC:-moc}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
OUT="${1:-/tmp/qt4-moc-sweep}"
mkdir -p "$OUT"

command -v "$MOC" >/dev/null || { echo "moc not found: $MOC (set QT4_MOC)" >&2; exit 1; }
"$MOC" -v || true

find "$ROOT/src/lib/src" "$ROOT/src/gui/src" -name "*.h" -exec grep -l "Q_OBJECT" {} \; | sort > "$OUT/filelist.txt"

: > "$OUT/summary.tsv"
fail=0
while IFS= read -r f; do
  safe=$(echo "$f" | tr '/' '_')
  err=$("$MOC" "$f" -o "$OUT/${safe}.cpp" 2>&1 >/dev/null) || true
  if [ -n "$err" ]; then
    fail=$((fail + 1))
    printf '%s\tFAIL\t%s\n' "$f" "$(echo "$err" | tr '\n' ' | ')" >> "$OUT/summary.tsv"
  else
    printf '%s\tOK\t\n' "$f" >> "$OUT/summary.tsv"
  fi
done < "$OUT/filelist.txt"

total=$(wc -l < "$OUT/filelist.txt")
echo "moc4 sweep: $((total - fail))/$total OK, $fail failed. Details: $OUT/summary.tsv"
