curDIR=$PWD
cd "$(dirname "$0")"
make taint_global_ciphertexts.test TARGET=intel64
cd ${curDIR}