#!/usr/bin/env bash
# Sensitivity sweeps of the Dash model (paper Section 7.1). Called by ../run-all.sh after it has built the
# right priv-gem5 branch, or directly:
#
#   ./sweeps/run-sweep.sh latency [JOBS]        branch dash-sweep: hash and block-cipher latencies
#   ./sweeps/run-sweep.sh hash-engines [JOBS]   branch dash-hash-engines: number of shared hash engines,
#                                               also with 4 engines at the 14- and 20-cycle hash
#   ./sweeps/run-sweep.sh collect latency|hash-engines   rewrite the CSVs from finished runs only
#
# Each configuration runs the committed bin-dash binaries of the 21 VIP-Bench workloads and lcl-billing.
# The script waits until all runs finish. It is resumable: finished runs are skipped.
# Runs:    sweeps/runs/<config>/<benchmark>/   (not in git)
# Results: stats/sweeps/final-ticks-<config>.csv, bill-cycles.csv, output-check.csv
set -u
SCRIPTS=$(cd "$(dirname "$0")/.." && pwd)
source "$SCRIPTS/paths.sh"
GEM5_DIR=${SWEEP_GEM5_DIR:-$GEM5_DIR}   # override to use another priv-gem5 checkout or worktree
RUNS=${RUNS:-$SCRIPTS/sweeps/runs}
OUT=$SCRIPTS/stats/sweeps

# name:hash_latency:encryption_latency:hash_engines (0 = unlimited). Paper model: hash 7, encryption 4.
LATENCY="base:7:4:0 hash3:3:4:0 hash14:14:4:0 hash20:20:4:0 enc8:7:8:0 enc16:7:16:0"
# An engine stays busy for as long as one hash takes (DASH_HASH_OCCUPANCY = hash latency).
ENGINES="engines1:7:4:1 engines2:7:4:2 engines4:7:4:4 engines4-hash14:14:4:4 engines4-hash20:20:4:4"
# Longest-running first, so the long jobs start immediately.
BENCHMARKS="gradient-descent rad-to-degree nonlinear-nn mnist-cnn parrando bubble-sort distinctness
edit-distance eulers-number-approx flood-fill fft-int kadane kepler-calc lda mersenne minspan nr-solver
shortest-path string-search tea-cipher triangle-count lcl-billing"

usage() { sed -n '2,13p' "$0" >&2; exit 1; }
mode=${1:-}; [ "$mode" = collect ] && { sweep=${2:-}; JOBS=0; } || { sweep=$mode; JOBS=${2:-$(nproc)}; }
case "$sweep" in
  latency) CONFIGS=$LATENCY ;;
  hash-engines) CONFIGS=$ENGINES ;;
  *) usage ;;
esac

run_one() {   # run_one NAME HASH ENC ENGINES BENCHMARK
  local name=$1 hash=$2 enc=$3 engines=$4 bmk=$5
  local dir=$RUNS/$name/$bmk bin=$BENCHMARK_HOME_DIR/$bmk/bin-dash
  [ "$bmk" = lcl-billing ] && bin=$BENCHMARK_HOME_DIR/lcl-billing/bin-golden/bin-dash
  grep -q '^Exiting @ tick' "$dir/stdout.txt" 2>/dev/null && return 0
  rm -rf "$dir"; mkdir -p "$dir"
  cp "$bin/$bmk.enc" "$bin/$bmk.enc.taints" "$dir/"
  [ "$bmk" = mnist-cnn ] && cp "$BENCHMARK_HOME_DIR"/mnist-cnn/{mnist-cnn.kan,mnist-test-x.knd} "$dir/"
  ln -s "$GEM5_DIR/ext" "$dir/ext"
  (cd "$dir" && DASH_HASH_LATENCY=$hash DASH_ENC_LATENCY=$enc DASH_HASH_ENGINES=$engines DASH_HASH_OCCUPANCY=$hash \
    "$GEM5_DIR/build/X86/gem5.opt" --debug-flags=ExecEnable --debug-file=/dev/null --stats-file=stats.txt \
    "$GEM5_DIR/configs/priv/vip-bench/$bmk-enc.py" "$enc" > stdout.txt 2> stderr.txt)
  echo "$(date -Is) done $name $bmk exit=$?" >> "$RUNS/progress.log"
}
export -f run_one; export RUNS GEM5_DIR BENCHMARK_HOME_DIR

if [ "$JOBS" -gt 0 ]; then
  mkdir -p "$RUNS"
  echo "$(date -Is) start $sweep on $(git -C "$GEM5_DIR" rev-parse --abbrev-ref HEAD 2>/dev/null || basename "$GEM5_DIR"), $JOBS jobs" >> "$RUNS/progress.log"
  for b in $BENCHMARKS; do for c in $CONFIGS; do echo "${c//:/ } $b"; done; done \
    | xargs -P "$JOBS" -L 1 bash -c 'run_one "$@"' _
fi

# Collect final ticks, cycles per bill (mean of the two households, linear reduction) and output checks.
tick() { grep -h '^Exiting @ tick' "$RUNS/$1/$2/stdout.txt" 2>/dev/null | grep -o '[0-9]\{6,\}' | head -1; }
clean() { sed -E 's/ ?cycles=[0-9]+//' "$1" | sort; }   # lcl-billing prints cycle counts, in run order
mkdir -p "$OUT"; touch "$OUT/bill-cycles.csv" "$OUT/output-check.csv"
for c in $CONFIGS; do
  name=${c%%:*}
  { echo "Benchmarks,Final Ticks"; for b in $BENCHMARKS; do echo "$b,$(tick "$name" "$b")"; done; } \
    > "$OUT/final-ticks-$name.csv"
  bill=$(grep -h 'reduction=linear' "$RUNS/$name/lcl-billing/m5out/lcl-billing.enc.out" 2>/dev/null \
         | grep -o 'cycles=[0-9]*' | cut -d= -f2 | awk '{ s += $1; k++ } END { if (k) printf "%.0f", s / k }')
  { grep -v "^$name," "$OUT/bill-cycles.csv" | grep -v '^Config,'; echo "$name,$bill"; } | sort > "$OUT/b.tmp"
  { echo "Config,Cycles per bill"; cat "$OUT/b.tmp"; } > "$OUT/bill-cycles.csv"; rm "$OUT/b.tmp"
  grep -v -e "^$name," -e "^Config," "$OUT/output-check.csv" > "$OUT/o.tmp"
  for b in $BENCHMARKS; do
    out=$RUNS/$name/$b/m5out/$b.enc.out ref=$BENCHMARK_HOME_DIR/$b/$b.enc.out
    # bin-golden is checked against the golden native run of the same input
    [ "$b" = lcl-billing ] && ref=$BENCHMARK_HOME_DIR/lcl-billing/results/golden-results/m5out-na/lcl-billing.na.out
    if [ ! -f "$out" ]; then v=missing
    elif diff -q <(clean "$out") <(clean "$ref") > /dev/null; then v=ok
    else v=WRONG; fi
    echo "$name,$b,$v"
  done >> "$OUT/o.tmp"
  { echo "Config,Benchmark,Output"; sort "$OUT/o.tmp"; } > "$OUT/output-check.csv"; rm "$OUT/o.tmp"
done
echo "Output check: $(grep -c ',ok$' "$OUT/output-check.csv") ok, $(grep -v '^Config,' "$OUT/output-check.csv" | grep -vc ',ok$') not ok" \
  "(details in stats/sweeps/output-check.csv)"
"$SCRIPTS/sweeps/summarize.sh"
