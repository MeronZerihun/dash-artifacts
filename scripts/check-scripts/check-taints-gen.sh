#!/bin/bash
source "${DASH_SCRIPTS:-$(pwd)}/paths.sh"

# Command: ./check-taints-gen [se/dash/dash-ae]

cd $BENCHMARK_HOME_DIR

for dir in $BENCHMARK_DIRS; do

    #  Check if taints are generated correctly
    lib=$(grep -P '^7' $dir/bin-$1/$dir.enc.taints | wc -l)
    push=$(grep 'push qword' $dir/bin-$1/$dir.enc.taints | wc -l)
    abort=$(grep 'Abort' $dir/bin-$1/$dir.enc.taints | wc -l)

    if [ $lib -gt 0 ]; then
        echo Tainted lib in $1/$dir.enc.taints
        exit 1 
    fi
    if [ $push -gt 0 ]; then
        echo push qword in $1/$dir.enc.taints
        exit 1
    fi
    if [ $abort -gt 0 ]; then
        echo abort in $1/$dir.enc.taints
        exit 1
    fi 

done
echo -e "\033[0;32mTaints are generated correctly\033[0m" 