#!/bin/bash

# import paths 
# REQUIRES variables for GEM5_DIR
source "${DASH_SCRIPTS:-$HOME/dash/dash-experiments-scripts}/paths.sh"



# parse script arguments 
# (these arguments can be updated to match project, 
# but any changes should also be reflected in other scripts)
gem5=${gem5:-clean} # clean, priv
bmk_ext=${bmk_ext:-na} # na, enc
gem5_branch=${gem5_branch:-} # se, se-ext
bmk=${bmk:-} # name of bmk dir
enc=${enc:-} # encryption latency
dir=${dir:-} # directory for pin taint metadata
id=${id:-} # experiment id
while [ $# -gt 0 ]; do
  case "$1" in
    --gem5=*)
      gem5="${1#*=}"
      ;;
    --bmk_ext=*)
      bmk_ext="${1#*=}"
      ;;
    --gem5_branch=*)
      gem5_branch="${1#*=}"
      ;;
    --bmk=*)
      bmk="${1#*=}"
      ;;
     --enc=*)
      enc="${1#*=}"
      ;;
    --dir=*)
      dir="${1#*=}"
      ;;
    --id=*)
      id="${1#*=}"
      ;;
    *)
      printf "***************************\n"
      printf "* Error: Invalid argument.*\n"
      printf "***************************\n"
      exit 1
  esac
  shift
done

mkdir -p results
BIN_DIR=bin

mkdir -p $BENCHMARK_HOME_DIR/$bmk/$BIN_DIR
cp -r $BENCHMARK_HOME_DIR/$bmk/$dir/* $BENCHMARK_HOME_DIR/$bmk/$BIN_DIR

RESULT_DIR=results
CUR_DIR=$PWD

# Running gem5 for native
if [ "$gem5" == "clean" ]; then
  GEM5_DIR=$(gem5_dir native)
else
  GEM5_DIR=$(gem5_dir "$gem5_branch")
fi

EXTRA_FLAG='--debug-flags=ExecEnable'
if [ "$gem5" != "clean" ]; then
  if [ "$GEM5_DEBUG" == "true" ]; then
    # EXTRA_FLAG='--debug-flags=ExecEnable,ExecMicro,priv,csd'
    EXTRA_FLAG='--debug-flags=ExecEnable,csd'
  fi
fi

if [ "$bmk_ext" == "na" ]; then
  CONFIG_FILE=$GEM5_DIR/configs/priv/vip-bench/$bmk-native.py
else
  CONFIG_FILE=$GEM5_DIR/configs/priv/vip-bench/$bmk-$bmk_ext.py
fi

# # color variables
# RED='\033[01;31m'
# GREEN='\033[0;32m'
# GREY='\033[00;33m'
# NC='\033[0m' # No Color
# printf "%%%% ${RED}WARNING:${NC} gem5 configuration files have not been updated. Using old config files.\n"

cd $BIN_DIR

ln -sf $GEM5_DIR/ext/ ./ext

nameId=$id
if [ -n "$nameId" ]; then
  nameId=$id
fi

# m5dir=m5out-$nameId$(date +'%Y.%m.%d-%H:%M')
m5dir=m5out-$nameId
if [ "$gem5" != "clean" ]; then
  # Default: AES-128 Latency
  encryption=40
  if [ -z "$enc" ]; then
    enc=$encryption
  fi
  # m5dir=m5out-priv-$enc-$nameId$(date +'%Y.%m.%d-%H:%M')
  m5dir=m5out-priv-$nameId
fi


if [ -z "$enc" ]; then
  $GEM5_DIR/build/X86/gem5.opt $EXTRA_FLAG --debug-file=debug.out --stats-file=stats.txt $CONFIG_FILE 
else
  $GEM5_DIR/build/X86/gem5.opt $EXTRA_FLAG --debug-file=debug.out --stats-file=stats.txt $CONFIG_FILE $enc
 
fi

cd $CUR_DIR
if [[ $bmk == "mnist-cnn" ]]; then
  cp $BIN_DIR/mnist-cnn.kan $RESULT_DIR/$m5dir
  cp $BIN_DIR/mnist-test-x.knd $RESULT_DIR/$m5dir
fi

# Check the simulated program output against the same binary run natively (<bmk>.<ext>.out, produced by
# the benchmark's Makefile). Cycle counts printed by lcl-billing are ignored. Results are appended to
# results/output-check.txt.
out=$BIN_DIR/m5out/$bmk.$bmk_ext.out
ref=$bmk.$bmk_ext.out
if [[ -f "$out" && -f "$ref" ]]; then
  if diff -q <(sed -E 's/cycles=[0-9]+//' "$out") <(sed -E 's/cycles=[0-9]+//' "$ref") > /dev/null; then
    verdict=ok
  else
    verdict="WRONG (differs from $ref)"
  fi
else
  verdict="not checked (missing $out or $ref)"
fi
echo "$m5dir $bmk output: $verdict" | tee -a $RESULT_DIR/output-check.txt

if [[ $GEM5_DEBUG == true || $GEM5_BMK_RESULTS == true ]]; then
  cp $BIN_DIR/m5out/stats.txt $RESULT_DIR/$m5dir-stats.txt
  mv $BIN_DIR/m5out $RESULT_DIR/$m5dir 
elif [[ $GEM5_M5OUT_STATS == true ]]; then
  mv $BIN_DIR/m5out/stats.txt $RESULT_DIR/$m5dir-stats.txt
fi

rm -rf $BIN_DIR/m5out
if [ $GEM5_DEBUG != true ]; then
  rm -rf $BIN_DIR
fi


