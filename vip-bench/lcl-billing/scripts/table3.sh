#!/usr/bin/env bash
# Compute the cost of one monthly bill (paper §7.3) from gem5 output.
#
# Usage (from inside lcl-billing/):
#   scripts/table3.sh [RESULTS_DIR] [GHZ]
#     RESULTS_DIR  holds m5out-na/, m5out-priv-se/, m5out-priv-dash/  (default: results/golden-results)
#     GHZ          simulated clock frequency                          (default: 2.5)
#
# Reads the [LCL] timing lines that lcl-billing prints, one per timed bill:
#   [LCL] reduction=linear household=MAC002951 month=2013-07 slots=1488 cycles=482348
# For each configuration it reports the mean cycles per bill over the households
# (linear reduction), the time per bill, the spread between households (max-min over
# mean), and the cost of the tree reduction relative to the linear one.
set -eu

DIR=${1:-results/golden-results}
GHZ=${2:-2.5}

lcl_lines() {   # lcl_lines CONFIG_DIR: the [LCL] lines of that configuration's run
  local f
  f=$(ls "$DIR/$1"/lcl-billing.*.out 2>/dev/null | head -1)
  [ -n "$f" ] || { echo "ERROR: no lcl-billing.*.out in $DIR/$1" >&2; exit 1; }
  grep '^\[LCL\]' "$f"
}

summarize() {   # summarize NAME CONFIG_DIR -> "NAME linear_mean spread tree_over_linear"
  lcl_lines "$2" | awk -v name="$1" '
    { for (i = 2; i <= NF; i++) { split($i, kv, "="); f[kv[1]] = kv[2] }
      c = f["cycles"] + 0
      if (f["reduction"] == "linear") { ls += c; ln++; if (ln == 1 || c < lmin) lmin = c; if (c > lmax) lmax = c }
      else if (f["reduction"] == "tree") { ts += c; tn++ } }
    END {
      if (ln == 0) { print "ERROR: no linear-reduction lines for " name > "/dev/stderr"; exit 1 }
      lm = ls / ln
      printf "%s %.1f %.6f %s\n", name, lm, (lmax - lmin) / lm, (tn ? sprintf("%.3f", (ts / tn) / lm) : "NA") }'
}

{
  summarize Native m5out-na
  summarize SE     m5out-priv-se
  summarize Dash   m5out-priv-dash
} | awk -v ghz="$GHZ" '
  { name[NR] = $1; mean[NR] = $2; spread[NR] = $3; tree[NR] = $4 }
  END {
    printf "Cost of one monthly bill (linear reduction, mean of the households, %s GHz)\n\n", ghz
    printf "%-14s %15s %15s %10s %16s\n", "Configuration", "Cycles per bill", "Time per bill", "Spread", "Tree / linear"
    for (i = 1; i <= NR; i++) {
      s = spread[i] * 100
      sp = (s < 0.01) ? "<0.01%" : sprintf("%.2f%%", s)
      printf "%-14s %15.0f %12.1f us %10s %15s%s\n", name[i], mean[i], mean[i] / (ghz * 1000), sp, tree[i], (tree[i] == "NA" ? "" : "x")
    }
    printf "\nDash / SE:     %.2fx\nDash / Native: %.2fx\n", mean[3] / mean[2], mean[3] / mean[1]
  }'
