#!/bin/bash
# Build na/do/enc binaries for every benchmark, but only when something that
# determines them has changed: sources, any header the compiler reads (config.h,
# the enc_lib_*.h in use, generated inputs such as lcl_input.h), Makefiles,
# compile flags, or compiler version. See common/fingerprint.sh.
#
# Usage: ./build-all-benchmarks.sh [label] [dir]   (arguments kept for compatibility)
#   FORCE=1 ./build-all-benchmarks.sh        rebuild everything
# Benchmarks rebuilt in this run are listed in rebuilt-binaries.txt.
source "${DASH_SCRIPTS:-$(pwd)}/paths.sh"
source "$(dirname "$0")/common/fingerprint.sh"

curDIR=$PWD
CC_BUILD=${CC_BUILD:-gcc-5}
CXX_BUILD=${CXX_BUILD:-g++-5}
: > "$curDIR/rebuilt-binaries.txt"
failed=0

echo "%% Building all benchmarks... "
for dir in $BENCHMARK_DIRS; do
    bdir=$BENCHMARK_HOME_DIR/$dir
    fp=$(build_fingerprint "$bdir")
    stamp=$bdir/bin/.build.fp

    if [ "${FORCE:-0}" != 1 ] && [ -f "$bdir/bin/$dir.na" ] && [ -f "$bdir/bin/$dir.do" ] \
       && [ -f "$bdir/bin/$dir.enc" ] && [ "$(cat "$stamp" 2>/dev/null)" = "$fp" ]; then
        echo "%% $dir: up to date"
        continue
    fi
    echo "%% $dir: building (inputs changed or binaries missing)"
    cd "$bdir"

    rm -rf bin
    mkdir bin
    ok=1

    make clean
    make 'MODE=na' CC=$CC_BUILD CXX=$CXX_BUILD build || ok=0; [ -f $dir.na ] || ok=0
    [ $ok = 1 ] && ./$dir.na > $dir.na.out
    [ $ok = 1 ] && mv $dir.na bin/

    make clean
    [ $ok = 1 ] && { make 'MODE=do' CC=$CC_BUILD CXX=$CXX_BUILD build || ok=0; [ -f $dir.do ] || ok=0; }
    [ $ok = 1 ] && mv $dir.do bin/

    make clean
    [ $ok = 1 ] && { make 'MODE=enc' CC=$CC_BUILD CXX=$CXX_BUILD build || ok=0; [ -f $dir.enc ] || ok=0; }
    [ $ok = 1 ] && ./$dir.enc > $dir.enc.out
    [ $ok = 1 ] && mv $dir.enc bin/

    if [ $dir == "mnist-cnn" ]; then
        cp mnist-test-x.knd bin/
        cp mnist-cnn.kan bin/
    fi

    make clean
    cd "$curDIR"

    if [ $ok = 1 ]; then
        echo "$fp" > "$stamp"          # written only after a complete, successful build
        config_fingerprint "$bdir" > "$bdir/bin/.build.config"
        echo "$dir" >> "$curDIR/rebuilt-binaries.txt"
    else
        echo "%% $dir: BUILD FAILED (will be retried next run)"
        failed=1
    fi
done

if [ -s rebuilt-binaries.txt ]; then
    echo "%% Rebuilt: $(tr '\n' ' ' < rebuilt-binaries.txt)"
    echo "%% Run generate-all-metadata.sh to regenerate their taints."
fi
exit $failed