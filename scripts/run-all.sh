#!/bin/bash

source "$(cd "$(dirname "$0")" && pwd)/paths.sh"

set -e # Exit script if encountered an error

KCIPHER_128=3 
KCIPHER_320=4 
# OCB mode: https://eprint.iacr.org/2001/026.pdf
KCIPHER_OCB=10 

curDIR=$PWD

#  ---- For metadata generation Only ----
if [ "$1" == "se-meta" ]; then

    # Configure Encrypted library
    cd $BENCHMARK_HOME_DIR
    ln -sf configs/config.mk.se config.mk
    ln -sf configs/config.h.se config.h
    
    # Build benchmarks, generate taints
    cd $SCRIPTS 
    FORCE=1 ./build-all-benchmarks.sh $1 bin-$1 
    ./generate-all-metadata.sh --dir=bin-$1

fi
if [ "$1" == "dash-meta" ]; then

    # Configure Encrypted Library
    cd $BENCHMARK_HOME_DIR
    ln -sf configs/config.mk.dash config.mk
    ln -sf configs/config.h.dash config.h
    
    # Build benchmarks, generate taints
    cd $SCRIPTS
    ./build-all-benchmarks.sh $1 bin-$1
    ./generate-all-metadata.sh --dir=bin-$1

fi
if [ "$1" == "dash-ae-meta" ]; then

    # Configure Encrypted Library
    cd $BENCHMARK_HOME_DIR
    ln -sf configs/config.mk.dash-ae config.mk
    ln -sf configs/config.h.dash-ae config.h
    
    # Build benchmarks, generate taints
    cd $SCRIPTS
    ./build-all-benchmarks.sh $1 bin-$1
    ./generate-all-metadata.sh --dir=bin-$1

fi

# ---- Gem5 Experiments ----

# Native/Unprotected Baseline
if [[ "$1" == "na" ]]; then
    # Build gem5
    build_model native

    # Set encrypted library
    cd $BENCHMARK_HOME_DIR
    ln -sf configs/config.mk.se config.mk
    ln -sf configs/config.h.se config.h
    
    cd $SCRIPTS
    # Build benchmarks 
    ./build-all-benchmarks.sh $1 bin-se 
    
    # Run gem5
    ./run-gem5-experiments.sh --gem5=clean --gem5_branch=master --bmk_ext=$1 --dir=bin-se --id=$1
fi

# Optimized SE (Data Confidentiality Baseline)
if [ "$1" == "se" ]; then
    # Build gem5
    build_model $1

    # Set encrypted library
    cd $BENCHMARK_HOME_DIR
    ln -sf configs/config.mk.se config.mk
    ln -sf configs/config.h.se config.h
    
    # Build benchmarks, generate taints
    cd $SCRIPTS
    FORCE=1 ./build-all-benchmarks.sh $1 bin-$1 
    ./generate-all-metadata.sh --dir=bin-$1
    
    # Run gem5
    ./run-gem5-experiments.sh --gem5=priv --gem5_branch=$1 --bmk_ext=enc --enc=$KCIPHER_128 --dir=bin-$1 --id=$1
fi

# Compiler Overhead
if [ "$1" == "dash-opt-no-hash" ]; then
    # Build gem5
    build_model se

    # Set encrypted library
    cd $BENCHMARK_HOME_DIR
    ln -sf configs/config.mk.dash config.mk
    ln -sf configs/config.h.dash config.h
    
    # Build benchmarks, generate taints
    cd $SCRIPTS
    ./build-all-benchmarks.sh dash bin-dash
    ./generate-all-metadata.sh --dir=bin-dash
    
    ./run-gem5-experiments.sh --gem5=priv --gem5_branch=se --bmk_ext=enc --enc=$KCIPHER_128 --dir=bin-dash --id=$1
fi

# Memory Overhead
if [ "$1" == "dash-no-hash" ]; then

    # Build gem5
    build_model $1

    # Set encrypted library
    cd $BENCHMARK_HOME_DIR
    ln -sf configs/config.mk.dash config.mk
    ln -sf configs/config.h.dash config.h
    
    # Build benchmarks, generate taints
    cd $SCRIPTS
    ./build-all-benchmarks.sh dash bin-dash
    ./generate-all-metadata.sh --dir=bin-dash
    
    # Run gem5
    ./run-gem5-experiments.sh --gem5=priv --gem5_branch=$1 --bmk_ext=enc --enc=$KCIPHER_320 --dir=bin-dash --id=$1
fi

# Hash Overhead
if [ "$1" == "dash" ]; then
    # Build gem5
    build_model $1

    # Set encrypted library
    cd $BENCHMARK_HOME_DIR    
    ln -sf configs/config.mk.dash config.mk
    ln -sf configs/config.h.dash config.h
    
    # Build benchmarks, generate taints
    cd $SCRIPTS
    FORCE=1 ./build-all-benchmarks.sh $1 bin-$1
    ./generate-all-metadata.sh --dir=bin-$1
    
    # Run gem5
    ./run-gem5-experiments.sh --gem5=priv --gem5_branch=$1 --bmk_ext=enc --enc=$KCIPHER_320 --dir=bin-$1 --id=$1

fi

# Authenticated Encryption Overhead
if [ "$1" == "dash-ae" ]; then

    # Build gem5
    build_model $1

    # Set encrypted library
    cd $BENCHMARK_HOME_DIR
    ln -sf configs/config.mk.$1 config.mk
    ln -sf configs/config.h.$1 config.h
    
    # Build benchmarks, generate taints
    cd $SCRIPTS
    FORCE=1 ./build-all-benchmarks.sh $1 bin-$1
    ./generate-all-metadata.sh --dir=bin-$1
    
    # Run gem5
    ./run-gem5-experiments.sh --gem5=priv --gem5_branch=$1 --bmk_ext=enc --enc=$KCIPHER_OCB --dir=bin-$1 --id=$1
fi

# Idealized Model
if [ "$1" == "dash-ideal" ]; then

    myGem5=$1
    myBmk=se

    # Build gem5
    build_model $1

    # Set encrypted library
    cd $BENCHMARK_HOME_DIR
    ln -sf configs/config.mk.se config.mk
    ln -sf configs/config.h.se config.h
    
    # Build benchmarks, generate taints
    cd $SCRIPTS
    ./build-all-benchmarks.sh se bin-se
    ./generate-all-metadata.sh --dir=bin-se
    
    # Run gem5
    ./run-gem5-experiments.sh --gem5=priv --gem5_branch=$1 --bmk_ext=enc --enc=$KCIPHER_128 --dir=bin-se --id=$1
fi


# ---- Sensitivity sweeps (Section 7.1) ----
# Each sweep runs the committed bin-dash binaries of every workload and lcl-billing under several
# configurations, waits until all runs finish, and writes stats/sweeps/. See sweeps/run-sweep.sh.

# Hash latency 3/14/20 cycles and block-cipher latency 8/16 cycles (paper model: 7 and 4)
if [ "$1" == "sweep-latency" ]; then
    build_model dash-sweep

    cd $SCRIPTS
    SWEEP_GEM5_DIR=$GEM5_DIR ./sweeps/run-sweep.sh latency $2
fi

# 1, 2 or 4 shared hash engines, each busy 7 cycles per hash (paper model: unlimited),
# and 4 engines with a 14- or 20-cycle hash
if [ "$1" == "sweep-hash-engines" ]; then
    build_model dash-hash-engines

    cd $SCRIPTS
    SWEEP_GEM5_DIR=$GEM5_DIR ./sweeps/run-sweep.sh hash-engines $2
fi
