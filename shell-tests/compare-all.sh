#!/bin/sh
# Compares the results already in shell-tests/out (every session); exit 1 if any differs.
HERE="$(cd "$(dirname "$0")" && pwd)"; status=0
for d in "$HERE/out" "$HERE"/out/steps-*; do [ -f "$d/shell.json" ] || continue; python3 "$HERE/compare.py" "$d" > "$d/compare.txt" 2>&1 || { status=1; echo "FAIL $(basename "$d")"; grep -A3 FAIL "$d/compare.txt" | head -20; }; done
[ $status = 0 ] && echo "all sessions PASS"; exit $status
