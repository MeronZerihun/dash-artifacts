#!/usr/bin/env bash
# One-command correctness validation for lcl-billing (native, no gem5).
#
#   1. checks Python, its packages, the data files and the VIP-Bench setup
#   2. finds households with near-complete 2013 data and samples N of them
#      (deterministic: the same N gives the same sample every time)
#   3. runs scripts/validate.sh over the sample and the chosen months
#   4. always restores your lcl_input.h / lcl-billing.out (validation overwrites them)
#   5. on success: deletes its working files and build outputs, keeps a summary
#      on failure: keeps everything in .validation/ for debugging
#
# Usage (from inside lcl-billing/):
#   scripts/run_validation.sh [-r readings.csv] [-t tariff] [-n households]
#                             [-m "2013-01 2013-07 ..."] [-p python]
# Defaults: -r lcl_dtou_2013.csv  -t tariffs.xlsx  -n 10  -m all of 2013
#           -p $PYTHON, else ~/lcl-venv/bin/python, else python3
set -u

READINGS=lcl_dtou_2013.csv
TARIFF=tariffs.xlsx
N=10
MONTHS="2013-01 2013-02 2013-03 2013-04 2013-05 2013-06 2013-07 2013-08 2013-09 2013-10 2013-11 2013-12"
PY=${PYTHON:-}
while getopts "r:t:n:m:p:h" o; do
  case $o in
    r) READINGS=$OPTARG ;; t) TARIFF=$OPTARG ;; n) N=$OPTARG ;;
    m) MONTHS=$OPTARG ;;   p) PY=$OPTARG ;;
    *) sed -n '2,20p' "$0"; exit 1 ;;
  esac
done
if [ -z "$PY" ]; then
  if [ -x "$HOME/lcl-venv/bin/python" ]; then PY=$HOME/lcl-venv/bin/python; else PY=python3; fi
fi

WORK=.validation
SUMMARY=validation-summary.txt
fail() { echo "ERROR: $*"; exit 1; }

# ---- 1. preflight -------------------------------------------------------
[ -f lcl-billing.cpp ] && [ -f scripts/validate.sh ] || fail "run from inside lcl-billing/"
for f in ../config.h ../config.mk ../Makefile ../common/utils.h; do
  [ -e "$f" ] || fail "missing $f (lcl-billing/ must sit inside your VIP-Bench tree)"
done
[ -f "$READINGS" ] || fail "readings file not found: $READINGS"
[ -f "$TARIFF" ] || fail "tariff file not found: $TARIFF"
"$PY" -c 'import sys; assert sys.version_info >= (3, 6)' 2>/dev/null \
  || fail "$PY is not Python 3.6+ (set -p or PYTHON to your Python 3)"
"$PY" -c 'import openpyxl' 2>/dev/null || case "$TARIFF" in *.xlsx)
  fail "openpyxl missing: $PY -m pip install openpyxl (or uv pip install --python $PY openpyxl)";; esac
"$PY" -c '
try:
    from zoneinfo import ZoneInfo
except ImportError:
    from backports.zoneinfo import ZoneInfo
ZoneInfo("Europe/London")' 2>/dev/null \
  || fail "time zone data missing: $PY -m pip install tzdata (plus backports.zoneinfo on Python < 3.9)"
echo "python: $("$PY" --version 2>&1) ($PY)"

# ---- 2. save the current input; always put it back ----------------------
rm -rf "$WORK"; mkdir -p "$WORK"
for f in lcl_input.h lcl-billing.out; do [ -f "$f" ] && cp "$f" "$WORK/$f.saved"; done
restore() {
  for f in lcl_input.h lcl-billing.out; do
    [ -f "$WORK/$f.saved" ] && cp "$WORK/$f.saved" "$f"
  done
}
trap restore EXIT

# Quick build check before the long run
make -s MODE=na clean build > "$WORK/precheck.log" 2>&1 \
  || fail "native build failed; see $WORK/precheck.log (is ../config.h the standard VIP config?)"

# ---- 3. sample households with near-complete 2013 data ------------------
echo "finding households with >= 95% of 2013's half-hours..."
awk -F, 'NR > 1 && $4 !~ /Null/ { n[$1]++ } END { for (h in n) print h, n[h] }' "$READINGS" \
  | sort > "$WORK/household_counts.txt"
awk '$2 >= 16644 { print $1 }' "$WORK/household_counts.txt" > "$WORK/full_year.txt"
total=$(wc -l < "$WORK/full_year.txt")
[ "$total" -ge 1 ] || fail "no household has >= 95% coverage; check $READINGS (see $WORK/household_counts.txt)"
[ "$N" -gt "$total" ] && N=$total
seeded() { openssl enc -aes-256-ctr -pass pass:lcl-validation -nosalt </dev/zero 2>/dev/null; }
if command -v openssl >/dev/null; then
  shuf -n "$N" --random-source=<(seeded) "$WORK/full_year.txt" > "$WORK/households.txt"
else
  head -n "$N" "$WORK/full_year.txt" > "$WORK/households.txt"
fi
nmonths=$(echo $MONTHS | wc -w)
echo "validating $N of $total households x $nmonths month(s) = $((N * nmonths)) household-months"

# ---- 4. run validation ------------------------------------------------------
start=$(date +%s)
PYTHON="$PY" bash scripts/validate.sh "$READINGS" "$TARIFF" "$WORK/households.txt" $MONTHS \
  2>&1 | tee "$WORK/validation.log"
elapsed=$(( $(date +%s) - start ))

result=$(grep -E '^pass=' "$WORK/validation.log" | tail -1)
fails=$(grep -c '^FAIL' "$WORK/validation.log")
other_skips=$(grep '^SKIP' "$WORK/validation.log" | grep -vcE 'slots missing|missing more than')
data_skips=$(grep '^SKIP' "$WORK/validation.log" | grep -cE 'slots missing|missing more than')
passes=$(echo "$result" | sed -n 's/^pass=\([0-9]*\).*/\1/p')

# ---- 5. success: summarize and clean up; failure: keep everything -------
if [ -n "$result" ] && [ "$fails" -eq 0 ] && [ "$other_skips" -eq 0 ] && [ "${passes:-0}" -gt 0 ]; then
  {
    echo "lcl-billing validation: PASSED ($(date -Is))"
    echo "data: $READINGS, tariff: $TARIFF, python: $("$PY" --version 2>&1)"
    echo "households: $N sampled from $total with >= 95% 2013 coverage"
    echo "months: $MONTHS"
    echo "household-months billed and matched: $((passes / 2)) (each checked in NA and DO modes, all enabled reduction shapes)"
    echo "household-months skipped for missing data: $data_skips"
    echo "result line: $result"
    echo "runtime: ${elapsed}s"
    echo "households:"; sed 's/^/  /' "$WORK/households.txt"
  } > "$SUMMARY"
  restore; trap - EXIT
  make -s MODE=na clean > /dev/null 2>&1; rm -f ./*.o FOO
  rm -rf "$WORK"
  echo; echo "PASSED. Working files removed; summary in $SUMMARY"
  cat "$SUMMARY" | sed -n '1,7p'
else
  echo
  echo "NOT PASSED: $fails failure(s), $other_skips unexpected skip(s). Everything kept in $WORK/:"
  echo "  validation.log  households.txt  household_counts.txt  full_year.txt"
  echo "Your lcl_input.h and lcl-billing.out have been restored."
  exit 1
fi