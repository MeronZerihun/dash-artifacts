# Dynamic Instruction Tagging 
This repository contains a dynamic instruction tagging tool implemented using Intel Pin, inspired by prior taint analysis work [reference](https://shell-storm.org/blog/Taint-analysis-and-pattern-matching-with-Pin/). The implementation is available under the [source/tools/InsnTagging](./source/tools/InsnTagging) directory.

The tool identifies instructions that operate on encrypted values and distinguishes between memory operations and register operations. The resulting instruction tags are consumed by the gem5 timing models to account for data-movement overheads for memory instructions and encryption and hash-related overheads for register instructions.

## Tagging Overview

Encrypted values are identified using global zero-valued markers defined in the encrypted data libraries. Before program instrumentation begins, the Pin tool locates the memory addresses of these markers and initializes them as tainted. Taint is propagated through registers and memory during execution, and instructions that operate on tainted operands are recorded accordingly.

## Building and Running the Tool

The instruction tagging tool is built using the `build_tool.sh` script. The instruction tagging is executed by the `get_insn_taint.sh` script, which runs the Pin-based instrumentation on a benchmark executable. These scripts are invoked automatically by the top-level experiment workflow but can also be run independently.

## Sample Usage
```bash
# Clone repository

# (this folder is taint-tool/ in the artifact)
PIN_DIR=~/dash-artifacts/taint-tool

# Build instruction tagging tool
cd $PIN_DIR/source/tools/InsnTagging
./build_tool.sh

# Running Instruction Tagging
./get_insn_taint.sh <benchmark-executable> <output-file-name>
```
