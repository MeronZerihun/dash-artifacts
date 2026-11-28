#!/usr/bin/env bash
# Build "stats/Performance Evaluation.csv" (the performance summary behind Figure 6) from
# stats/final-ticks-*.csv. Run after collect-stats/get-final-ticks.sh for every experiment.
#
# Columns: final ticks per configuration; each configuration over SE; the stacked differences over SE
# shown in Figure 6 (compiler, memory, hash, authenticated encryption); and slowdowns over native.
# The GEOMEAN row uses geometric means of the ratios, and its stacked differences are differences of
# those geometric means. "enc_lib.cpp?" marks workloads that use routines from enc_lib.cpp.
set -eu
STATS=$(cd "$(dirname "$0")/../stats" && pwd)

# benchmark id : label : enc_lib.cpp?
ROWS="bubble-sort:Bubble-Sort:no distinctness:Distinctness:no edit-distance:Edit-Distance:no
eulers-number-approx:Euler-Approx.:no flood-fill:Flood-Fill:yes fft-int:FFT-Int:yes
gradient-descent:Gradient-Descent:no kadane:Kadane:no kepler-calc:Kepler-Calc.:yes lda:LDA:yes
mersenne:Mersenne:no minspan:Min-Span.:no mnist-cnn:Mnist-CNN:yes nonlinear-nn:Nonlinear-NN:no
nr-solver:NR-Solver:no parrando:Parrando:yes rad-to-degree:Rad-to-Degree:no
shortest-path:Shortest-Path:no string-search:String-Search:no tea-cipher:Tea-Cipher:no
triangle-count:Triangle-Count:no"
CONFIGS="na se dash-opt-no-hash dash-no-hash dash dash-ae dash-ideal"

tick() {
  local t; t=$(awk -F, -v b="$2" '$1 == b { print $2 }' "$STATS/final-ticks-$1.csv")
  [ -n "$t" ] || { echo "missing: $1 $2" >&2; exit 1; }; echo "$t"
}

for r in $ROWS; do
  IFS=: read -r id label enc <<< "$r"
  line="$label $enc"; for c in $CONFIGS; do line+=" $(tick "$c" "$id")"; done; echo "$line"
done | awk '
  function commas(x,   s, o) { s = sprintf("%.0f", x); o = ""
    while (length(s) > 3) { o = "," substr(s, length(s) - 2) o; s = substr(s, 1, length(s) - 3) }
    return "\"" s o "\"" }
  function r(x,   s) { s = sprintf("%.2f", x); return s == "-0.00" ? "0.00" : s }
  BEGIN {
    print "Final Sim Ticks,,,,,,,,,,Compared to SE,,,,,,SE Baseline Stacked Differences,,,,,Compared to Native,,,"
    print "Benchmarks,enc_lib.cpp?,native,se,dash-opt-no-hash,dash-no-hash,dash,dash-ae,dash-ideal,," \
          "dash-opt-no-hash,dash-no-hash,dash,dash-ae,dash-ideal,," \
          "Compiler Overheads,Memory Overheads,Hash Overheads,Authenticated Encryption Overheads,," \
          "SE,Dash,Dash w/ Authenticated Encryption,Dash Ideal"
  }
  { n++; na = $3; se = $4
    opt = $5 / se; nh = $6 / se; d = $7 / se; ae = $8 / se; id = $9 / se
    g[1] += log(opt); g[2] += log(nh); g[3] += log(d); g[4] += log(ae); g[5] += log(id)
    g[6] += log(se / na); g[7] += log($7 / na); g[8] += log($8 / na); g[9] += log($9 / na)
    printf "%s,%s", $1, $2; for (k = 3; k <= 9; k++) printf ",%s", commas($k)
    printf ",,%.2f,%.2f,%.2f,%.2f,%.2f", opt, nh, d, ae, id
    printf ",,%.2f,%s,%s,%s", opt, r(nh - opt), r(d - nh), r(ae - d)
    printf ",,%.2f,%.2f,%.2f,%.2f\n", se / na, $7 / na, $8 / na, $9 / na }
  END {
    for (k = 1; k <= 9; k++) m[k] = exp(g[k] / n)
    printf "GEOMEAN,,,,,,,,,,%.2f,%.2f,%.2f,%.2f,%.2f", m[1], m[2], m[3], m[4], m[5]
    printf ",,%.2f,%s,%s,%s", m[1], r(m[2] - m[1]), r(m[3] - m[2]), r(m[4] - m[3])
    printf ",,%.2f,%.2f,%.2f,%.2f\n", m[6], m[7], m[8], m[9] }' > "$STATS/Performance Evaluation.csv"
echo "wrote stats/Performance Evaluation.csv"
