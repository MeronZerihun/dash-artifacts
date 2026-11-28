#!/usr/bin/env bash
# Correctness check across many household-months (native, not gem5).
# For each household-month: regenerate lcl_input.h, rebuild NA and DO, and
# diff against the Python reference. Each build runs every reduction shape
# enabled in the Makefile and checks they agree, so one build covers both.
#
# Usage:
#   PYTHON=/path/to/python3 scripts/validate.sh <readings.csv> \
#       <tariff file> <households.txt> 2013-03 2013-07 ...
set -u
PY=${PYTHON:-python3}
GLOB=$1
TARIFF=$2
HOUSEHOLDS=$3
shift 3

echo "using $("$PY" --version 2>&1) at $PY"
pass=0
fail=0
skip=0

while read -r hh; do
  [ -z "$hh" ] && continue
  for month in "$@"; do
    if ! err=$("$PY" scripts/lcl_extract.py \
          --readings "$GLOB" --tariff "$TARIFF" \
          --household "$hh" --month "$month" 2>&1 >/dev/null); then
      echo "SKIP $hh $month: ${err##*$'\n'}"
      skip=$((skip + 1))
      continue
    fi
    for mode in na do; do
      if make -s MODE=$mode clean build test > /dev/null 2>&1; then
        pass=$((pass + 1))
      else
        fail=$((fail + 1))
        echo "FAIL $hh $month $mode"
      fi
    done
  done
done < "$HOUSEHOLDS"

echo "pass=$pass fail=$fail skipped=$skip"
[ "$fail" -eq 0 ]