#!/bin/bash
# Generate taints/metadata for every benchmark's .enc binary, but only when that
# binary's contents (or the tagging tool) changed since its taints were made.
#
# Usage: ./generate-all-metadata.sh --dir=<copy dir>     (e.g. --dir=dash)
#   FORCE=1 ./generate-all-metadata.sh --dir=...         regenerate everything
source "$(cd "$(dirname "$0")" && pwd)/paths.sh"
source "$(dirname "$0")/common/fingerprint.sh"

# start pin metadata runs for each benchmark
# move pin results into corresponding file in each benchmark dir
curDIR=$PWD

copy_dir=""
while [ $# -gt 0 ]; do
  case "$1" in
    --dir=*)
      copy_dir="${1#*=}"
      ;;
      esac
  shift
done

# Safety: with an empty copy dir, "rm -rf $BENCHMARK_HOME_DIR/$dir/$copy_dir/"
# below would delete the whole benchmark directory.
if [ -z "$copy_dir" ] || [ "$copy_dir" = "." ] || [ "$copy_dir" = "bin" ]; then
  echo "ERROR: give a copy directory with --dir=<name> (not empty, '.' or 'bin')"
  exit 1
fi

# Intel Pin is not redistributed with the artifact: taint-tool/setup-pin.sh downloads it.
if [ ! -x "$PIN_DIR/pin" ]; then
  echo "ERROR: no Pin kit in $PIN_DIR (run $PIN_DIR/setup-pin.sh first; see $PIN_DIR/README.md)"
  exit 1
fi

# Build Instruction Taint tracking tool
$PIN_DIR/source/tools/InsnTagging/build_tool.sh

# Fingerprint of the tagging tool: changes to it also invalidate taints.
tool_fp=$(cd $PIN_DIR/source/tools/InsnTagging && \
          find . -maxdepth 1 -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.sh' -o -name 'makefile*' -o -name 'Makefile*' \) \
               -print0 | sort -z | xargs -0 sha256sum | sha256sum | cut -d' ' -f1)

config_mismatch=0
echo "%% Generating metadata for all benchmarks... "
for dir in $BENCHMARK_DIRS; do
    bdir=$BENCHMARK_HOME_DIR/$dir
    if [ ! -f "$bdir/bin/$dir.enc" ]; then
        echo "%% $dir: no bin/$dir.enc (build it first); skipping"
        continue
    fi
    want="$(file_hash "$bdir/bin/$dir.enc") $tool_fp"
    stamp=$bdir/$copy_dir/.taints.fp

    # Refuse to overwrite this copy dir with binaries built under another config.
    bin_cfg=$(cat "$bdir/bin/.build.config" 2>/dev/null || echo unknown)
    old_cfg=$(cat "$bdir/$copy_dir/.taints.config" 2>/dev/null || echo none)
    if [ "${FORCE:-0}" != 1 ] && [ "$old_cfg" != none ] && [ "$old_cfg" != "$bin_cfg" ]; then
        echo "%% $dir: ERROR: bin/ holds binaries built with a different config.h/config.mk"
        echo "%%   than $copy_dir/ was generated from. Switch to the right config and rebuild,"
        echo "%%   or use FORCE=1 if the configuration change is intended. Skipping."
        config_mismatch=1
        continue
    fi

    if [ "${FORCE:-0}" != 1 ] && [ -f "$bdir/$copy_dir/$dir.enc.taints" ] \
       && [ "$(cat "$stamp" 2>/dev/null)" = "$want" ]; then
        echo "%% $dir: taints up to date"
        continue
    fi

    rm -rf $BENCHMARK_HOME_DIR/$dir/$copy_dir/

    echo "%% Generating for" $dir

    cp common/generate-metadata.sh $BENCHMARK_HOME_DIR/$dir/

    cd $BENCHMARK_HOME_DIR/$dir
    objdump -dS bin/$dir.enc > bin/$dir.enc.dump

    cd $curDIR
    cd $PIN_DIR/source/tools/InsnTagging
    mkdir -p out

    ./get_insn_taint.sh $BENCHMARK_HOME_DIR/$dir/bin/$dir.enc $dir.enc

    # Sanitize: Remove library functions (not tainted) and push qword (extra LD is already accounted)
    grep -Pv '^7' out/$dir.enc.taints > out/temp.taints
    grep -v 'push qword' out/temp.taints > out/$dir.enc.taints

    mv out/$dir.enc.taints $BENCHMARK_HOME_DIR/$dir/bin/
    mv out/$dir.enc.out    $BENCHMARK_HOME_DIR/$dir/bin/$dir.enc.pin

    mkdir -p $BENCHMARK_HOME_DIR/$dir/$copy_dir
    cp -r $BENCHMARK_HOME_DIR/$dir/bin/* $BENCHMARK_HOME_DIR/$dir/$copy_dir/

    rm -r out/
    cd $curDIR

    abort=$(grep 'Abort' $BENCHMARK_HOME_DIR/$dir/$copy_dir/$dir.enc.taints)
    readarray -t match_arr <<< "$abort"
    if [[ -n "$abort" ]]; then
      echo Aborts exist in $dir.enc.taints
      for match in "${match_arr[@]}"; do
        line=($match)
        insAddr=${line[2]}
        if [[ $insAddr != 7* ]]; then
          echo Found abort in $dir.enc.taints: $match
          exit 1
        else
          grep -Fv "$match" $BENCHMARK_HOME_DIR/$dir/$copy_dir/$dir.enc.taints > $BENCHMARK_HOME_DIR/$dir/$copy_dir/taints.out
          mv $BENCHMARK_HOME_DIR/$dir/$copy_dir/taints.out $BENCHMARK_HOME_DIR/$dir/$copy_dir/$dir.enc.taints
        fi
      done
    fi

    # Record what these taints were generated from (only after success).
    echo "$want" > "$stamp"
    echo "$bin_cfg" > "$bdir/$copy_dir/.taints.config"
    echo "%%      done."
done
[ "$config_mismatch" = 0 ] || exit 1