# Dash artifacts

Artifacts for the paper "Dash: Hardware-Enforced Safe Data Disclosure Under Privacy Requirements": the performance
evaluation (gem5), the billing case study, and the scripts that produce every number in the paper.

## Contents

```text
dash-artifacts/
├── scripts/      experiment scripts: build benchmarks, tag instructions, run gem5, collect results, plot Figure 6
├── vip-bench/    VIP-Bench workloads with Dash's encrypted data layouts, and the lcl-billing workload
├── taint-tool/   Intel Pin tool that marks the instructions that operate on encrypted values
│                 (Pin itself is downloaded by taint-tool/setup-pin.sh)
└── case-study/   billing case study: what half-hourly readings reveal (§3.1), the functional model of Dash,
                  the disclosure attacks (§7.2, Table 2), and mutation testing (§7.2)
```

The gem5 timing models are in a second repository, `dash-gem5-models`. Clone both next to each other:

```text
~/dash-artifacts/     this repository
~/dash-gem5-models/   gem5 models (or set DASH_GEM5 to its path)
```

## Setup (Ubuntu 18.04, as root)
```bash
apt update && apt install -y python2.7 python2.7-dev wget g++-5 gcc-5 build-essential git m4 scons \
  zlib1g zlib1g-dev libprotobuf-dev protobuf-compiler libprotoc-dev libgoogle-perftools-dev
echo 'alias python=/usr/bin/python2.7' >> ~/.bashrc && source ~/.bashrc
wget https://bootstrap.pypa.io/pip/2.7/get-pip.py && python get-pip.py
pip install six        # fixes the gem5 build error "Module six not found"

# Sanity check: build one model
~/dash-gem5-models/setup-model.sh dash --build

# Intel Pin 3.14 for the instruction tagging (not redistributed; see taint-tool/README.md)
~/dash-artifacts/taint-tool/setup-pin.sh
```
More on gem5 dependencies: <https://old.gem5.org/Dependencies.html>.

## Performance evaluation (§7.3, §7.4, Figure 6)
`scripts/run-all.sh <experiment>` builds the gem5 model (in its own tree under `~/dash-gem5-models/trees/`), builds the
benchmarks, generates the instruction tags and starts one gem5 run per workload. All results come from the timing
models, so the host hardware does not change them. A full run takes several hours.

| Experiment | Paper (Fig. 6) | gem5 model | Binaries |
|---|---|---|---|
| `na` | Native | `native` | `bin-se` (native build) |
| `se` | Data confidentiality | `se` | `bin-se` |
| `dash-opt-no-hash` | Compiler | `se` | `bin-dash` |
| `dash-no-hash` | Memory | `dash-no-hash` | `bin-dash` |
| `dash` | Hash (full Dash) | `dash` | `bin-dash` |
| `dash-ae` | Authenticated encryption | `dash-ae` | `bin-dash-ae` |
| `dash-ideal` | Idealized model | `dash-ideal` | `bin-se` |

```bash
cd ~/dash-artifacts/scripts
./run-all.sh na          # then se, dash-opt-no-hash, dash-no-hash, dash, dash-ae, dash-ideal
```

Runs continue in the background. Experiments that rebuild the benchmarks share the benchmark directories, so wait
for one experiment's runs to finish before starting the next.

**Cost per bill (§7.3).** `lcl-billing` is one of the workloads in `scripts/paths.sh`. To keep its cycles per bill,
set `GEM5_BMK_RESULTS=true` in `scripts/paths.sh` before running `na`, `se` and `dash`. See
`vip-bench/lcl-billing/README.md` for the full steps.

**Sensitivity of the timing model (Appendix C).** Each sweep runs the 21 workloads and lcl-billing under several
configurations, in parallel (default: one job per core), and waits until all runs finish:

```bash
./run-all.sh sweep-latency [JOBS]        # model dash-sweep: hash 3/14/20 cycles, block cipher 8/16 cycles
./run-all.sh sweep-hash-engines [JOBS]   # model dash-hash-engines: 1, 2 or 4 shared hash engines,
                                         #   and 4 engines with a 14- or 20-cycle hash
```

A sweep can be stopped and restarted, and finished runs are skipped.

## Results
`scripts/stats/` holds the paper's results, all as CSV:
- `final-ticks-*.csv`: final gem5 ticks per workload for each experiment.
- `Performance Evaluation.csv`: every workload's slowdown over SE and over native, and the stacked differences
  shown in Figure 6, with geometric means.
- `sweeps/`: final ticks for each sweep configuration, `bill-cycles.csv`, and `output-check.csv`.

These CSVs are the record of the paper's runs. The gem5 run logs behind them
(`vip-bench/<benchmark>/results/run-<experiment>.out`) are included only for `na`; the logs of the paper's runs of
the other six experiments were not kept. To recompute the paper's numbers from the CSVs:

```bash
cd ~/dash-artifacts/scripts
./collect-stats/make-summary.sh                   # -> stats/Performance Evaluation.csv (GEOMEAN: Dash 3.23x native, 2.11x SE)
./plot-vip-stacked.sh [OUTPUT.pdf]                # Figure 6 (default vip_stacked.pdf) and its summary numbers
./sweeps/summarize.sh                             # Appendix C: slowdowns and cycles per bill
```

After your own runs, first collect each experiment's final ticks from its run logs, then run the commands above:

```bash
./collect-stats/get-final-ticks.sh <experiment>   # -> stats/final-ticks-<experiment>.csv (replaces the paper's)
```

`get-final-ticks.sh` stops without changing the CSV if a workload has no finished run log. Keep a copy of
`stats/` if you want to compare your results with the paper's.

`plot-vip-stacked.sh` needs only `pdflatex` with `pgfplots`, `libertine` and `newtx`.

**Output check.** Every run compares the simulated program's output with the same binary run natively
(`<benchmark>.<ext>.out`) and appends the verdict to `results/output-check.txt` in the benchmark directory
(sweeps: `stats/sweeps/output-check.csv`). Cycle counts printed by lcl-billing are ignored.

## Billing case study (§3.1, §7.2)
See `case-study/README.md`. It downloads the Low Carbon London data, reproduces Figure 2 and Table 2, and runs the
mutation testing. It needs Python 3 and a C++ compiler, and no gem5.

## Licences
- Code written for Dash (`scripts/`, `case-study/`, the tagging tool's scripts): MIT, see `LICENSE`.
- `vip-bench/`: VIP-Bench, modified for Dash, under the Apache License 2.0 (`vip-bench/LICENSE`, `vip-bench/NOTICE`).
- `taint-tool/`: see `taint-tool/NOTICE`. Intel Pin is not included; `setup-pin.sh` downloads it under Intel's licence.
- `case-study/dash-model/blake3/`: BLAKE3 reference implementation, CC0 1.0 or Apache License 2.0.
- Data: Low Carbon London project, UK Power Networks, "SmartMeter Energy Consumption Data in London Households",
  London Datastore, CC-BY. Only the July 2013 readings of two households are included, converted to Wh per
  half-hour slot (`vip-bench/lcl-billing/lcl_input.h` and the lcl-billing binaries); the rest is downloaded.
- The gem5 models (`dash-gem5-models`): gem5's licence (`gem5/LICENSE`, `gem5/COPYING`); the Dash changes in
  `models/*.patch` and `setup-model.sh` are under the MIT License (`LICENSE` there).
