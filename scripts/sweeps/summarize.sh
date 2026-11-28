#!/usr/bin/env bash
# Print the sweep results quoted in the paper (Section 7.1) from stats/sweeps/.
# For each configuration: geometric-mean slowdown of Dash over native and over SE across the 21 VIP-Bench
# workloads (native and SE ticks from stats/final-ticks-{na,se}.csv), the change relative to the paper's
# model (stats/final-ticks-dash.csv), and the cycles per bill of lcl-billing.
set -u
STATS=$(cd "$(dirname "$0")/../stats" && pwd)
VIP="bubble-sort distinctness edit-distance eulers-number-approx flood-fill fft-int gradient-descent
kadane kepler-calc lda mersenne minspan mnist-cnn nonlinear-nn nr-solver parrando rad-to-degree
shortest-path string-search tea-cipher triangle-count"

tick() { awk -F, -v b="$2" '$1 == b { print $2 }' "$1"; }   # tick CSV BENCHMARK

printf "%-9s %6s %13s %9s %10s %15s\n" Config Done "Dash/native" "Dash/SE" "vs paper" "Cycles per bill"
for f in "$STATS"/sweeps/final-ticks-*.csv; do
  name=$(basename "$f" .csv); name=${name#final-ticks-}
  n=0; lna=0; lse=0; ld=0
  for b in $VIP; do
    t=$(tick "$f" "$b"); [ -n "$t" ] || continue
    n=$((n + 1))
    read -r lna lse ld <<< "$(awk -v t="$t" -v a="$lna" -v s="$lse" -v d="$ld" \
      -v na="$(tick "$STATS/final-ticks-na.csv" "$b")" -v se="$(tick "$STATS/final-ticks-se.csv" "$b")" \
      -v ds="$(tick "$STATS/final-ticks-dash.csv" "$b")" \
      'BEGIN { print a + log(t / na), s + log(t / se), d + log(t / ds) }')"
  done
  bill=$(awk -F, -v c="$name" '$1 == c { print $2 }' "$STATS/sweeps/bill-cycles.csv")
  awk -v name="$name" -v n="$n" -v a="$lna" -v s="$lse" -v d="$ld" -v bill="${bill:--}" 'BEGIN {
    if (n == 0) { printf "%-9s %3d/21 %13s %9s %10s %15s\n", name, 0, "-", "-", "-", bill; exit }
    printf "%-9s %3d/21 %12.2fx %8.2fx %9.3fx %15s\n", name, n, exp(a / n), exp(s / n), exp(d / n), bill }'
done
echo "Paper model (stats/final-ticks-dash.csv): hash 7 cycles, encryption 4 cycles, unlimited hash engines."
