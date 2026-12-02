#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Crank estimator acceptance on simulated takes: exits non-zero if any check fails.
#   tools/crank_check.sh [OUTDIR]
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PY="${PYTHON:-$ROOT/.venv/bin/python}"
OUT="${1:-$ROOT/build/crank_sim}"
mkdir -p "$OUT"
fail=0
for cfg in "scan 20 1" "fast 20 1" "scan 24 2" "scan 30 3"; do
    set -- $cfg
    log="$OUT/sim_$1_$2_$3.csv"
    "$PY" "$ROOT/tools/crank_sim.py" "$log" --mode "$1" --detents "$2" --seed "$3" > /dev/null
    echo "== $1 sampling, $2 detents, seed $3"
    res="$("$PY" "$ROOT/tools/crank_eval.py" "$log" --set detents="$2" | grep -E '^(ripple|stop|strokes)')"
    echo "$res"
    if echo "$res" | grep -q FAIL; then fail=1; fi
done
[ "$fail" = 0 ] && echo "crank: all PASS" || { echo "crank: FAIL"; exit 1; }
