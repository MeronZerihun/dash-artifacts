# Content fingerprints for deciding when to rebuild binaries and regenerate taints.
# Sourced by build-all-benchmarks.sh and generate-all-metadata.sh.
#
# build_fingerprint DIR
#   Hash of everything that determines DIR's binaries, for modes na, do and enc:
#     - the exact compile and link commands make would run (so flag changes count,
#       e.g. REDUCE / RUN_TREE, or a different config.mk)
#     - the contents of every file those compiles read: sources and all headers
#       found by the compiler itself (benchmark headers, ../config.h, the
#       enc_lib_*.h the config pulls in, generated inputs like lcl_input.h, ...)
#     - the benchmark Makefile, ../Makefile, ../config.mk
#     - the compiler versions
#   Prints the hash, or "unknown-<random>" if it can't be computed (which forces
#   a rebuild: when in doubt, rebuild).
#
# file_hash FILE      SHA-256 of a file's contents ("missing" if absent)

FP_CC=${CC_BUILD:-gcc-5}
FP_CXX=${CXX_BUILD:-g++-5}

file_hash() {
  if [ -f "$1" ]; then sha256sum "$1" | cut -d' ' -f1; else echo missing; fi
}

# Files read by one compile command: rerun it with -MM (dependency listing only).
_compile_deps() {
  local cmd=$1
  # drop "-o <obj>" and "-c", ask for dependencies instead
  cmd=$(printf '%s' "$cmd" | sed -E 's/ -o [^ ]+/ /; s/ -c / /')
  bash -c "$cmd -MM" 2>/dev/null \
    | sed 's/\\$//' | tr ' ' '\n' | grep -v ':$' | grep -v '^$'
}

build_fingerprint() {
  local dir=$1 mode cmds files f
  (
    cd "$dir" || exit 1
    {
      echo "cc: $($FP_CC --version 2>/dev/null | head -1)"
      echo "cxx: $($FP_CXX --version 2>/dev/null | head -1)"
      for f in Makefile ../Makefile ../config.mk; do
        echo "$f $(file_hash "$(readlink -f "$f" 2>/dev/null || echo "$f")")"
      done
      for mode in na do enc; do
        cmds=$(make -n -B MODE=$mode CC=$FP_CC CXX=$FP_CXX build 2>/dev/null) || {
          echo "unknown-$RANDOM$RANDOM"; continue; }
        echo "== $mode commands"; printf '%s\n' "$cmds"
        files=$(printf '%s\n' "$cmds" | grep -- ' -c ' | while read -r line; do
                  _compile_deps "$line"; done | sort -u)
        [ -n "$files" ] || echo "unknown-$RANDOM$RANDOM"
        echo "== $mode inputs"
        for f in $files; do echo "$f $(file_hash "$f")"; done
      done
    } | sha256sum | cut -d' ' -f1
  )
}

# config_fingerprint DIR: hash of the VIP-Bench configuration a benchmark is built
# with (../config.h and ../config.mk, following symlinks). Used to stop taints for
# one configuration's copy dir (e.g. se) being regenerated from another
# configuration's binaries (e.g. dash) that happen to be in bin/.
config_fingerprint() {
  local dir=$1 f
  for f in "$dir/../config.h" "$dir/../config.mk"; do
    file_hash "$(readlink -f "$f" 2>/dev/null || echo "$f")"
  done | sha256sum | cut -d' ' -f1
}
