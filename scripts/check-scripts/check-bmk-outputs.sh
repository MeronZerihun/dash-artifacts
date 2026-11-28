#!/bin/bash
source "${DASH_SCRIPTS:-$(pwd)}/paths.sh"

# Command: ./check-bmk-outputs.sh m5out-priv-[experiment-id]
# Gem5 benchmark outputs are generated when GEM5_BMK_RESULTS in paths.sh is set to true

curDIR=$PWD

cd $BENCHMARK_HOME_DIR

for dir in $BENCHMARK_DIRS; do

    # Check benchmark output with gem5 simulated output
    check=$(diff $dir/$dir.enc.out $dir/results/$1*/$dir.enc.out | grep "^[<>]" | wc -l)
    
    if [ $check -gt 0 ]; then
        echo -e "\033[0;31mgem5 result for $dir is incorrect.\033[0m"
    else
        echo -e "\033[0;32mgem5 result for $dir is correct.\033[0m"
    fi

done