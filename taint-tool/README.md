# Dynamic Instruction Tagging
This folder contains a dynamic instruction tagging tool implemented using Intel Pin, inspired by prior taint analysis work [reference](https://shell-storm.org/blog/Taint-analysis-and-pattern-matching-with-Pin/). The implementation is in the [source/tools/InsnTagging](./source/tools/InsnTagging) directory.

The tool identifies instructions that operate on encrypted values and distinguishes between memory operations and register operations. The resulting instruction tags are consumed by the gem5 timing models to account for data-movement overheads for memory instructions and encryption and hash-related overheads for register instructions.

## Tagging Overview

Encrypted values are identified using global zero-valued markers defined in the encrypted data libraries. Before program instrumentation begins, the Pin tool locates the memory addresses of these markers and initializes them as tainted. Taint is propagated through registers and memory during execution, and instructions that operate on tainted operands are recorded accordingly.

## Intel Pin (download required)

The tool runs on **Intel Pin 3.14, build 98223** (`pin-3.14-98223-gb010a12c6-gcc-linux`). Pin itself is not included:
its licence (the Intel EULA, with `licensing/redist.txt` in the kit) allows redistributing only the kit's
`source/tools/` and `source/launcher/` folders. `setup-pin.sh` downloads the kit from Intel and unpacks it into this
folder, around the tool, so that this folder becomes the Pin kit root that the experiment scripts use (`PIN_DIR`).
Downloading Pin means accepting Intel's licence for it.

```bash
cd ~/dash-artifacts/taint-tool
./setup-pin.sh                       # downloads pin-3.14-98223-gb010a12c6-gcc-linux.tar.gz from Intel
./setup-pin.sh /path/to/pin-3.14-98223-gb010a12c6-gcc-linux.tar.gz   # or use a kit you downloaded yourself
```

The script checks that `./pin -version` reports `pin-3.14-98223-b010a12c6`. If Intel moves the download, find the
same kit in Intel's Pin archive ("Pin 3.14", gcc, Linux) and pass it as the argument, or set `PIN_URL`.

## Building and Running the Tool

The instruction tagging tool is built using the `build_tool.sh` script. The instruction tagging is executed by the `get_insn_taint.sh` script, which runs the Pin-based instrumentation on a benchmark executable. These scripts are invoked automatically by the top-level experiment workflow (`scripts/run-all.sh`) but can also be run independently.

## Sample Usage
```bash
PIN_DIR=~/dash-artifacts/taint-tool
$PIN_DIR/setup-pin.sh                # once

# Build instruction tagging tool
cd $PIN_DIR/source/tools/InsnTagging
./build_tool.sh

# Running Instruction Tagging
./get_insn_taint.sh <benchmark-executable> <output-file-name>
```
