#!/bin/bash

# Collect final ticks from run stats
# Command: ./get-final-ticks.sh [experiment-id]

# import paths 
# REQUIRES variables for benchmark home directory and 
# list of benchmarks
source "$(cd "$(dirname "$0")/.." && pwd)/paths.sh"

curDIR=$PWD

mkdir -p $SCRIPTS/stats

stat=results/run*$1.out
output=$SCRIPTS/stats/final-ticks-$1.csv

echo Benchmarks,Final Ticks > $output
for dir in $BENCHMARK_DIRS; do
    cd $BENCHMARK_HOME_DIR/$dir
    # Benchmark name
    tick=$dir,

    # Get run output
    tick_msg=$(grep -rh 'Exiting @ tick' $stat)
    IFS=' ' read -r -a arr <<< "${tick_msg}"
    tick+=${arr[6]}
    
    echo -e $tick >> $output

    cd $curDIR
done

