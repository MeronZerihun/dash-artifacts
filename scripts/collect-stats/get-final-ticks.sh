#!/bin/bash

# Collect final ticks from the gem5 run logs of one experiment into stats/final-ticks-<experiment>.csv
# Command: ./get-final-ticks.sh [experiment-id]
#
# Reads vip-bench/<benchmark>/results/run*<experiment-id>.out, which run-all.sh writes for every run. The
# artifact ships these logs only for `na`; the other experiments' CSVs in stats/ are the record of the
# paper's runs. If any workload has no finished run log, the script stops and leaves the existing CSV
# unchanged. lcl-billing is not part of Figure 6 and is skipped (its cost per bill: vip-bench/lcl-billing).

# import paths
# REQUIRES variables for benchmark home directory and
# list of benchmarks
source "$(cd "$(dirname "$0")/.." && pwd)/paths.sh"

curDIR=$PWD

mkdir -p $SCRIPTS/stats

stat=results/run*$1.out
output=$SCRIPTS/stats/final-ticks-$1.csv
tmp=$output.tmp
missing=""

echo Benchmarks,Final Ticks > $tmp
for dir in $BENCHMARK_DIRS; do
    [ "$dir" = lcl-billing ] && continue
    cd $BENCHMARK_HOME_DIR/$dir
    # Benchmark name
    tick=$dir,

    # Get run output
    tick_msg=$(grep -rh 'Exiting @ tick' $stat 2>/dev/null)
    IFS=' ' read -r -a arr <<< "${tick_msg}"
    [ -n "${arr[6]:-}" ] || missing+=" $dir"
    tick+=${arr[6]:-}

    echo -e $tick >> $tmp

    cd $curDIR
done

if [ -n "$missing" ]; then
    rm -f $tmp
    echo "ERROR: no finished run log (results/run*$1.out) for:$missing" >&2
    echo "       $output was left unchanged." >&2
    exit 1
fi
mv $tmp $output
