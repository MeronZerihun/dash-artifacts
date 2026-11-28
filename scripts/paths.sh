# Directory setup. Two layouts are supported, detected automatically:
#  - development: ~/dash/{dash-experiments-scripts, priv-gem5 (one git branch per model), native-gem5, vip-bench,
#                 encrypted-datatype-taint-tracking}
#  - artifact:    <root>/{scripts, vip-bench, taint-tool, case-study}, with the dash-gem5-models clone next to <root>
#                 (as dash-gem5-models/ or dash-gem5/; its setup-model.sh makes one source tree per model under trees/)
# Scripts that are copied into benchmark directories find this file through DASH_SCRIPTS.
SCRIPTS=${DASH_SCRIPTS:-$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)}
export DASH_SCRIPTS=$SCRIPTS
HOME_DIR=$(dirname "$SCRIPTS")
BENCHMARK_HOME_DIR=$HOME_DIR/vip-bench
if [ -d "$HOME_DIR/priv-gem5" ]; then
  DASH_GEM5=
  GEM5_DIR=$HOME_DIR/priv-gem5
  CLEAN_GEM5_DIR=$HOME_DIR/native-gem5
  PIN_DIR=$HOME_DIR/encrypted-datatype-taint-tracking
else
  if [ -z "${DASH_GEM5:-}" ]; then
    DASH_GEM5=$(dirname "$HOME_DIR")/dash-gem5-models
    [ -d "$DASH_GEM5" ] || DASH_GEM5=$(dirname "$HOME_DIR")/dash-gem5
  fi
  export DASH_GEM5
  GEM5_DIR=$DASH_GEM5/trees/dash
  CLEAN_GEM5_DIR=$DASH_GEM5/trees/native
  PIN_DIR=$HOME_DIR/taint-tool
fi

# gem5_dir MODEL: the source tree of a gem5 model (native, se, dash-no-hash, dash, dash-ae, dash-ideal, ...)
gem5_dir() {
  if [ -n "$DASH_GEM5" ]; then echo "$DASH_GEM5/trees/$1"
  elif [ "$1" = native ]; then echo "$CLEAN_GEM5_DIR"
  else echo "$GEM5_DIR"; fi
}
# build_model MODEL: build gem5.opt for a model, then point GEM5_DIR at its source tree
build_model() {
  if [ -n "$DASH_GEM5" ]; then "$DASH_GEM5/setup-model.sh" "$1" --build || return 1
  elif [ "$1" = native ]; then (cd "$CLEAN_GEM5_DIR" && CC=gcc-5 CXX=g++-5 scons build/X86/gem5.opt -j8) || return 1
  else (cd "$GEM5_DIR" && git checkout "$1" && CC=gcc-5 CXX=g++-5 scons build/X86/gem5.opt -j8) || return 1; fi
  GEM5_DIR=$(gem5_dir "$1")
}

GEM5_DEBUG=false
GEM5_BMK_RESULTS=false
GEM5_M5OUT_STATS=false

BENCHMARK_DIRS=${BENCHMARK_DIRS:-"bubble-sort distinctness edit-distance eulers-number-approx  flood-fill fft-int gradient-descent kadane kepler-calc lcl-billing lda mersenne minspan mnist-cnn nonlinear-nn nr-solver parrando rad-to-degree shortest-path string-search tea-cipher triangle-count"}

# Formatting 
RED='\033[0;31m'
GREEN='\033[0;32m'
GREY='\033[0;33m'
NC='\033[0m' # No Color

