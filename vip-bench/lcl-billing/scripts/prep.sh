#!/usr/bin/env bash
# Prepare lcl-billing for gem5 in one command:
#       scripts/prep.sh [optional: --setup-python]
#   1. (optional) set up a private Python 3 virtual environment 
#   2. generate the input: low/high households for one month (make_input.py)
#   3. check it builds natively and the bills match (make MODE=na ... test)
#   4. (optional) run the correctness validation (run_validation.sh)
# Afterwards lcl_input.h / lcl-billing.out hold the gem5 input from step 2.
#
# The virtual environment is never activated, so the system Python (e.g. the
# Python 2.7 an older gem5 build needs) and your PATH are left unchanged.
#
# Usage (from inside lcl-billing/):
#   scripts/prep.sh [options]
#
# Options:
#   --setup-python      create the Python 3 environment if it doesn't exist
#   --venv DIR          environment location            (default: ~/lcl-venv)
#   --python PATH       use this Python 3 instead of the environment
#   --month YYYY-MM     month for the gem5 input        (default: 2013-07)
#   --readings FILE     filtered LCL readings           (default: lcl_dtou_2013.csv)
#   --tariff FILE       tariff schedule                 (default: tariffs.xlsx)
#   --validate N        validate N households           (default: 10)
#   --months "..."      months to validate              (default: all of 2013)
#   --no-validate       skip validation
#   -h, --help          show this help
set -eu

VENV=$HOME/lcl-venv
PY=""
SETUP=0
MONTH=2013-07
READINGS=lcl_dtou_2013.csv
TARIFF=tariffs.xlsx
VALIDATE_N=10
VALIDATE_MONTHS=""
DO_VALIDATE=1
PY_VERSION=3.11

usage() { sed -n '2,28p' "$0" | sed 's/^# \{0,1\}//'; }
die() { echo "ERROR: $*" >&2; exit 1; }
step() { echo; echo "==== $* ===="; }

while [ $# -gt 0 ]; do
  case $1 in
    --setup-python) SETUP=1 ;;
    --venv)       VENV=$2; shift ;;
    --python)     PY=$2; shift ;;
    --month)      MONTH=$2; shift ;;
    --readings)   READINGS=$2; shift ;;
    --tariff)     TARIFF=$2; shift ;;
    --validate)   VALIDATE_N=$2; shift ;;
    --months)     VALIDATE_MONTHS=$2; shift ;;
    --no-validate) DO_VALIDATE=0 ;;
    -h|--help)    usage; exit 0 ;;
    *)            usage; die "unknown option: $1" ;;
  esac
  shift
done

[ -f lcl-billing.cpp ] && [ -f scripts/make_input.py ] || die "run from inside lcl-billing/"
[ -f "$READINGS" ] || die "readings file not found: $READINGS"
[ -f "$TARIFF" ] || die "tariff file not found: $TARIFF"

# ---- 1. Python 3 --------------------------------------------------------
py_ok() {   # usable Python 3 with everything the scripts import?
  "$1" -c '
import sys
assert sys.version_info >= (3, 6)
import openpyxl
try:
    from zoneinfo import ZoneInfo
except ImportError:
    from backports.zoneinfo import ZoneInfo
ZoneInfo("Europe/London")' 2>/dev/null
}

install_uv() {   # standalone uv binary into ~/.local/bin (no root needed)
  UV=$(command -v uv 2>/dev/null || true)
  [ -z "$UV" ] && [ -x "$HOME/.local/bin/uv" ] && UV=$HOME/.local/bin/uv
  [ -n "$UV" ] && return 0
  case $(uname -m) in
    x86_64)  arch=x86_64 ;;
    aarch64|arm64) arch=aarch64 ;;
    *) return 1 ;;
  esac
  url=https://github.com/astral-sh/uv/releases/latest/download/uv-$arch-unknown-linux-gnu.tar.gz
  echo "installing uv to ~/.local/bin ..."
  mkdir -p "$HOME/.local/bin"
  tmp=$(mktemp -d)
  if curl -LsSf "$url" -o "$tmp/uv.tgz" && tar -xzf "$tmp/uv.tgz" -C "$tmp"; then
    find "$tmp" -type f \( -name uv -o -name uvx \) -exec cp {} "$HOME/.local/bin/" \;
    rm -rf "$tmp"
    UV=$HOME/.local/bin/uv
    [ -x "$UV" ]
  else
    rm -rf "$tmp"; return 1
  fi
}

setup_python() {
  step "Setting up Python 3 environment in $VENV"
  if [ -x "$VENV/bin/python" ]; then
    # Environment exists (e.g. from an earlier manual setup): add what's missing.
    echo "using existing $VENV; installing missing packages"
    if install_uv; then
      "$UV" pip install --python "$VENV/bin/python" openpyxl tzdata
    else
      "$VENV/bin/python" -m pip install --quiet openpyxl tzdata
    fi
    "$VENV/bin/python" -c 'import sys; sys.exit(sys.version_info < (3, 9))' 2>/dev/null \
      || "$VENV/bin/python" -m pip install --quiet backports.zoneinfo
    return
  fi
  if install_uv; then
    "$UV" venv --python "$PY_VERSION" "$VENV"
    "$UV" pip install --python "$VENV/bin/python" openpyxl tzdata
  else
    # Fallback: a system Python 3 with the venv module.
    sys_py=$(command -v python3 2>/dev/null || true)
    [ -n "$sys_py" ] || die "could not install uv and no system python3 found"
    echo "uv unavailable; using $sys_py -m venv"
    "$sys_py" -m venv "$VENV" || die "python3 -m venv failed (install python3-venv)"
    "$VENV/bin/python" -m pip install --quiet --upgrade pip
    "$VENV/bin/python" -m pip install --quiet openpyxl tzdata
    "$VENV/bin/python" -c 'import sys; sys.exit(sys.version_info < (3, 9))' \
      || "$VENV/bin/python" -m pip install --quiet backports.zoneinfo
  fi
}

if [ -z "$PY" ]; then
  if [ -x "$VENV/bin/python" ] && py_ok "$VENV/bin/python"; then
    PY=$VENV/bin/python
  elif [ "$SETUP" = 1 ]; then
    setup_python
    PY=$VENV/bin/python
  elif [ -x "$VENV/bin/python" ]; then
    die "$VENV is missing packages; rerun with --setup-python to add them"
  else
    die "no Python 3 environment at $VENV; rerun with --setup-python (or give --python PATH)"
  fi
fi
py_ok "$PY" || die "$PY lacks Python 3.6+, openpyxl or time zone data (try --setup-python)"
echo "python: $("$PY" --version 2>&1) ($PY)"

# ---- 2. generate input ------------------------------------------------------
step "Generating input for $MONTH"
"$PY" scripts/make_input.py --readings "$READINGS" --tariff "$TARIFF" --month "$MONTH"

# ---- 3. local check of that input -------------------------------------
step "Checking the input builds and the bills match (native)"
if make -s MODE=na clean build test > .prepare-check.log 2>&1; then
  rm -f .prepare-check.log
  echo "native build + bill check: OK"
else
  die "native check failed; see .prepare-check.log"
fi
make -s MODE=na clean > /dev/null 2>&1 || true

# ---- 4. validation ------------------------------------------------------
if [ "$DO_VALIDATE" = 1 ]; then
  step "Validating $VALIDATE_N households"
  args=(-p "$PY" -r "$READINGS" -t "$TARIFF" -n "$VALIDATE_N")
  [ -n "$VALIDATE_MONTHS" ] && args+=(-m "$VALIDATE_MONTHS")
  bash scripts/run_validation.sh "${args[@]}" || die "validation did not pass (details in .validation/)"
fi

# ---- summary ------------------------------------------------------------
step "Ready for gem5"
echo "input:     lcl_input.h, lcl-billing.out ($(grep -c '^LCL household' lcl-billing.out) households, $MONTH)"
echo "selection: inputs/selection-$MONTH.txt"
[ "$DO_VALIDATE" = 1 ] && echo "validation: validation-summary.txt"
echo "next:      build with make MODE=na / MODE=enc (no REDUCE) and run your launchers"