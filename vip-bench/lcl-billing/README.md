# lcl-billing: monthly smart-meter billing on Low Carbon London data

This VIP-Bench workload produces the performance results of the Dash paper's billing case study (§7.3, cost per bill). It bills households under the dynamic time-of-use (dToU) tariff of the Low Carbon London (LCL) trial, using their half-hourly readings. The same program, run on a functional model of Dash, produces the security results (§7.2, Table 2); that model is in the `case-study/` folder of this artifact.

## What the program does

`lcl-billing.cpp` takes a household's 1,488 half-hourly readings for a 31-day month, with a validity flag per half-hour, as encrypted inputs, and the tariff's price and price band for each half-hour as public inputs. It replaces missing readings obliviously with the month's mean and computes four outputs in exact integer arithmetic:

* the dToU bill,
* the bill under a flat tariff,
* the peak half-hour, and
* the energy used in High-price half-hours.

The program never branches on encrypted data. It sums over the month with either a linear or a tree reduction; these are two authorized variants with different dataflow graphs.

One executable bills every household in `lcl_input.h` for the same month. For each reduction it runs one untimed warm-up bill, then one timed bill per household; each household is a separate Dash computation round. It prints each household's bills once (after checking that both reductions agree), then one timing line per timed bill:

```text
[LCL] reduction=linear household=MAC002951 month=2013-07 slots=1488 cycles=482348
```

Cycles are read with `rdtsc` around the billing computation only, excluding loading the ciphertexts and disclosing the outputs. Inside gem5 these are simulated cycles; natively they are the host's TSC and not meaningful for performance.

## Files

| File | Purpose |
|---|---|
| `lcl-billing.cpp` | the billing program |
| `Makefile` | VIP-Bench build (`make MODE=na\|do\|enc clean build test`); `REDUCE=linear` or `REDUCE=tree` restricts the reductions run |
| `lcl_input.h`, `lcl-billing.out` | the paper's input (two households, July 2013) and its expected bills |
| `inputs/selection-2013-07.txt` | which households were selected, and why |
| `validation-summary.txt` | result of the last correctness validation |
| `bin-golden/` | the binaries and Pin instruction tags behind the cost per bill (`bin-se/`, `bin-dash/`) |
| `bin-repeats/` | the same for the repeated-household run (see [Why two households are enough](#why-two-households-are-enough)) |
| `results/golden-results/` | gem5 output behind the cost per bill: one `m5out-*` folder per configuration with `stats.txt` and the program's output |
| `results/repeats-results/` | gem5 output of the repeated-household run |
| `scripts/fetch_data.sh` | downloads and filters the LCL data; writes `lcl_dtou_2013.csv`, `tariffs.xlsx`, `data-manifest.txt` |
| `scripts/prep.sh` | one command: optional Python setup, input generation, native check, validation |
| `scripts/make_input.py` | selects the 5th- and 95th-percentile households for a month and generates the input |
| `scripts/lcl_extract.py` | generates the input for given households (used by the others) |
| `scripts/run_validation.sh`, `scripts/validate.sh` | native correctness check of many household-months against the Python reference |
| `scripts/table3.sh` | computes the cost per bill from gem5 output |

The LCL data are not included: `scripts/fetch_data.sh` downloads them.

## Reproducing the cost per bill

### 1. Get the data (~10 min, mostly download)

```bash
cd ~/dash-artifacts/vip-bench/lcl-billing
scripts/fetch_data.sh
```

This downloads the readings (~760 MB zip, into `lcl-data/`) and the tariff schedule from the London Datastore, filters the dToU households' 2013 readings into `lcl_dtou_2013.csv` (~900 MB), records checksums in `data-manifest.txt`, and checks them against the expected ones (listed in the case study README, "Expected checksums"); it stops with an error if the tariff schedule or the filtered CSV differ. If you already ran `make data` in the `lcl-billing` repository, link its files instead:

```bash
ln -s ~/dash-artifacts/case-study/data/lcl_dtou_2013.csv ~/dash-artifacts/case-study/data/tariffs.xlsx .
```

### 2. Generate and check the input (~2 min)

```bash
scripts/prep.sh --setup-python      # first time: creates a Python 3 environment in ~/lcl-venv
scripts/prep.sh                     # afterwards
```

This selects the households at the 5th and 95th percentiles of July 2013 consumption, among households with at least 98% of the month's readings (MAC002951 and MAC003157). It then writes `lcl_input.h` and `lcl-billing.out`, builds the program natively and checks its bills against the Python reference, and validates 10 sampled households across all of 2013 in the native and data-oblivious builds. The selection is deterministic, so the committed `lcl_input.h` is reproduced exactly. Use `--no-validate` to skip the validation, or `--validate N` to sample N households.

### 3. Run gem5 (~5 min per configuration, after gem5 is built)

The benchmark runs through the same workflow as the other VIP-Bench workloads (see the top-level `README.md` for setting up gem5 and Pin). In `scripts/paths.sh`, set:

```bash
BENCHMARK_DIRS="lcl-billing"
GEM5_BMK_RESULTS=true          # keep each run's m5out folder under lcl-billing/results/
```

Then run the three configurations of §7.3:

```bash
cd ~/dash-artifacts/scripts
./run-all.sh na       # native, unprotected execution
./run-all.sh se       # data confidentiality only (Sequestered Encryption)
./run-all.sh dash     # Dash
```

Each run writes `results/m5out-na`, `results/m5out-priv-se`, or `results/m5out-priv-dash`, with the program's output (including the `[LCL]` lines) in `lcl-billing.*.out`. Check that all four `[LCL]` lines are present in each, i.e., that gem5's instruction limit did not end the run early.

### 4. Compute the cost per bill

```bash
scripts/table3.sh results                     # your runs
scripts/table3.sh results/golden-results      # the runs behind the paper
```

For the paper's runs this prints:

```text
Configuration  Cycles per bill   Time per bill     Spread    Tree / linear
Native                   36156         14.5 us      4.31%           1.672x
SE                      104604         41.8 us      0.03%           1.464x
Dash                    482792        193.1 us      0.18%           1.419x

Dash / SE:     4.62x
Dash / Native: 13.35x
```

"Cycles per bill" is the mean over the two households under the linear reduction, at 2.5 GHz. "Spread" is the difference between the two households relative to the mean. "Tree / linear" is the cost of the tree reduction relative to the linear one, which the paper reports as 1.4× to 1.7×.

## Why two households are enough

Because the program never branches on encrypted data, its encrypted instruction stream depends only on the number of half-hours, not on the readings (§7.5 of the paper). Two observations in this folder support this:

* **Same instruction stream.** The two-household binaries (`bin-golden/`) and the repeated-household binaries (`bin-repeats/`) have different readings compiled in, yet their Pin instruction tags (`lcl-billing.enc.taints`) are byte-identical, and gem5 commits exactly the same number of encrypted operations of every class in both runs (`op_class_0::Encrypt*` in `stats.txt`).
* **Same cycles for the same position.** `results/repeats-results` bills one household (MAC003157) in both timed positions. It reproduces the main run's cycle counts exactly, position by position: 104,587 and 104,621 cycles under SE, and 482,348 and 483,237 under Dash. The small spread between households therefore comes from the order of the timed bills, not from their readings. Native execution, which branches on the readings, differs by 4.3% between the two households.

To reproduce the repeated-household run, generate its input, then rerun step 3 for `se` and `dash`:

```bash
~/lcl-venv/bin/python scripts/lcl_extract.py --readings lcl_dtou_2013.csv --tariff tariffs.xlsx \
    --household MAC003157 --household MAC003157 --month 2013-07 --allow-repeats
```

Run `scripts/prep.sh --no-validate` afterwards to restore the paper's input.

## Notes on the billing rules

* **Tariff.** `tariffs.xlsx` assigns each half-hour of 2013 to the High, Normal, or Low band. `lcl_extract.py` prices the bands at the trial's published dToU rates of 67.20, 11.76, and 3.99 p/kWh, and the flat tariff at 14.228 p/kWh (`--high-mp`, `--normal-mp`, `--low-mp`, `--flat-mp`). Some sources report the Low rate as 3.90 p/kWh instead. LCL publishes no standing charge, so it is zero.
* **Timestamps.** Following the UK Data Service user guide for this dataset (SN 7857), `lcl_extract.py` treats reading timestamps as the end of each half-hour in GMT and tariff timestamps as the start, and maps both to half-hour slots in UK local time, including both clock changes (`--reading-ts`, `--tariff-ts` override this).
* **Missing readings.** The program replaces a missing reading with the mean of the household's valid readings that month, without branching on which readings are missing.

## Attribution

Data: Low Carbon London project, UK Power Networks, "SmartMeter Energy Consumption Data in London Households", London Datastore, CC-BY.
