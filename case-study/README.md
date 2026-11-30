# Dash case study: smart-meter billing on Low Carbon London data

This repository holds the software side of the Dash paper's smart-meter billing case study:

| Paper result | What it shows | Where | Command | Time |
|---|---|---|---|---|
| §3.1, Fig. 2 | Half-hourly readings expose absences that the bill does not | `harm/` | `make harm` | ~1 min |
| §7.2, Table 2 | Dash releases the bill and refuses every other disclosure attempt | `dash-model/` | `make security` | ~15 s |
| §7.2 | No single-instruction mutation of the program yields a released, changed output | `dash-model/` | `make mutation` | ~2 min |

The performance results (§7.3) come from gem5 and live in the VIP-Bench repository; see [Performance](#performance-73).

* The **billing program** (`dash-model/bench/lcl-billing.cpp`) is the VIP-Bench workload `vip-bench/lcl-billing`. It computes four outputs per household-month: the dynamic time-of-use (dToU) bill, the bill under a flat tariff, the peak half-hour, and the energy used in High-price half-hours.
* The **data** are the Low Carbon London (LCL) trial's half-hourly readings, published by UK Power Networks under CC-BY. This repository does not contain them; `make data` downloads them and verifies their checksums.
* The **input-extraction script** (`dash-model/scripts/lcl_extract.py`) turns one month of one or more households' readings into `lcl_input.h` for the program. It also writes `lcl-billing.out`, the expected bills from an independent Python implementation of the same billing rules.

The billing program and the extraction script are byte-identical copies of the ones in `vip-bench/lcl-billing`, so the security and performance evaluations run the same code. `dash-model/SOURCES.sha256` pins both, and `make security` checks them.

```text
lcl-billing/
├── README.md
├── Makefile               make synth | data | harm | security | all | clean
├── scripts/
│   └── fetch_data.sh      download and filter the LCL data into data/, verify checksums
├── data/                  created by `make data`, not in git
├── harm/                  §3.1 and Fig. 2: what the readings reveal
│   ├── build_cache.py     CSV → compact NumPy cache (harm/lcl_cache_2013.npz)
│   ├── harm.py            absence rule, holiday comparison, Fig. 2
│   ├── tests/             checks on synthetic data
│   └── results/           expected output: summary.txt, households.csv, harm_figure.{pdf,png}
└── dash-model/            §7.2 and Table 2: functional model of Dash's evidence semantics
    ├── dash_evidence.h    encrypted types carrying a dataflow hash and a version label (Table 1)
    ├── config.h           maps the benchmark's VIP_* macros onto these types
    ├── billing_model.h    meter, trusted party, and cloud roles around the program
    ├── honest.cpp         honest rounds: both households, both reductions, all four outputs
    ├── attacks.cpp        adversary code for every row of Table 2
    ├── bench/             the billing program (pinned copy)
    ├── scripts/           lcl_extract.py (pinned copy)
    ├── SOURCES.sha256     checksums of the two pinned copies
    ├── blake3/            BLAKE3 1.5.4 reference C implementation (CC0 / Apache-2.0)
    ├── tests/             unit tests and a synthetic-data generator
    └── results/           expected output: attacks.md (Table 2), attacks.csv, honest.txt
```

## 0. Requirements

* Linux (tested on Ubuntu 18.04), `make`, `curl` or `wget`, `unzip`, `sha256sum`, and about 3 GB of free disk space.
* A C++11 compiler. The Makefiles default to `g++-5`/`gcc-5` to match the gem5 environment; any newer compiler works with `make CXX=g++ CC=gcc`.
* Python ≥ 3.6 with `numpy`, `matplotlib`, `openpyxl`, and `tzdata` (plus `backports.zoneinfo` on Python < 3.9). Point the Makefile at it with `PY`:

  ```bash
  python3 -m venv ~/lcl-venv
  ~/lcl-venv/bin/pip install numpy matplotlib openpyxl tzdata
  export PY=~/lcl-venv/bin/python      # or pass PY=... to every make command
  ```

## 1. Quick check without the real data (~30 s)

```bash
make synth PY=$PY
```

This generates synthetic data in the LCL format and runs the full pipeline on it: the model's unit tests, the honest rounds, the attack harness, and the harm analysis's tests. It checks that the code works; it does not reproduce paper numbers. Expected lines include `[DASH] attacks: all as expected` and `ALL CHECKS PASSED`.

## 2. Get the data (~10 min, mostly download)

```bash
make data
```

This runs `scripts/fetch_data.sh`. It downloads the LCL readings (~760 MB zip) and the tariff schedule from the London Datastore, and filters the readings to dToU households in 2013 without extracting the ~10 GB of CSVs to disk. It writes:

* `data/lcl_dtou_2013.csv`: half-hourly readings of the trial's 1,117 dToU households in 2013 (~900 MB)
* `data/tariffs.xlsx`: the trial's price for every half-hour
* `data/data-manifest.txt`: source URLs, SHA-256 checksums, and row and household counts

The script then checks the checksums of the tariff schedule and the filtered CSV against [ours](#expected-checksums) and stops with an error if they differ (`--no-verify` skips this). A different zip checksum alone only prints a note. If you already have the zip, use `scripts/fetch_data.sh --zip FILE --no-download` (with `tariffs.xlsx` in `data/`).

## 3. What the readings reveal: §3.1 and Fig. 2 (~1 min)

```bash
make harm PY=$PY
```

This builds a NumPy cache of the readings (`harm/build_cache.py`, ~40 s), runs `harm/harm.py` for August 2013, writes `harm/build/results/`, and checks that `summary.txt` and `households.csv` match the expected output in `harm/results/`. The figure is `harm/build/results/harm_figure.pdf`.

**The absence rule.** A day is *absent-like* if at most one half-hour between 07:00 and 23:00 (local time) exceeds the home's overnight minimum by more than δ = 60 Wh. A *multi-day absence* is two or more consecutive absent-like days. `summary.txt` repeats every result for δ = 30, 60, and 120 Wh.

**What to check against the paper** (in `summary.txt`):

| Paper claim | Line |
|---|---|
| 1,029 households with ≥ 98% of 2013's readings; 10 excluded as absent-like on most days; 1,019 analyzed | first line and `delta=60 Wh` |
| Christmas 9.6% vs. 2.2% of home-days (4.3×); Easter 6.9% vs. 3.6% (1.9×) | `delta=60 Wh`: `Christmas`, `Easter` |
| Ratios of 4.1–4.3× (Christmas) and 1.9–2.0× (Easter) across thresholds | the same lines for δ = 30 and 120 Wh |
| Homes A and B, with identical August 2013 dToU bills of £18.72 | `panels A/B` |

The holiday comparison uses the same weekdays one and two weeks before each holiday as controls. Households whose occupants are inactive during the day, such as night-shift workers, look absent-like on ordinary days too; they raise the control rate rather than the holiday peaks. Very low consumers produce false absence days, so a raw "X% of homes are absent" figure would not be meaningful, and the paper reports only the holiday comparison. LCL has no occupancy ground truth: these are patterns consistent with travel, not validated detections.

`harm/tests/check_harm.py` (run by `make synth`) validates the rule on synthetic data. It covers both clock changes, planted absences, regular routines that must never be flagged, timer loads, a null test with no planted trips, and agreement of the bills with `lcl_extract.py`.

## 4. Dash refuses unauthorized disclosures: §7.2 and Table 2 (~15 s)

```bash
make security PY=$PY
```

This extracts July and August 2013 for the two households used in the paper into `dash-model/inputs/`, then:

1. checks the pinned sources against `SOURCES.sha256`;
2. runs the unit tests (`tests/test_evidence.cpp`), including the paper's Fig. 3 example;
3. runs the honest July rounds and checks that the model's bills match the Python reference;
4. runs the attack harness against August, with July as the replayed month, and checks that the resulting table matches `dash-model/results/attacks.md`.

MAC002951 and MAC003157 are the households at the 5th and 95th percentiles of July 2013 consumption, among households with ≥ 98% of the month's readings. `vip-bench/lcl-billing/scripts/make_input.py` makes this selection deterministically.

**What the model is.** `dash_evidence.h` implements the semantics of the paper's Table 1 as C++ types. Each encrypted value carries its data value, a 128-bit dataflow hash (BLAKE3, truncated), and a 64-bit version label, and the only way to read a value is `Enclave::disclose(x, g)`, which models `enc_disclose`. The billing program compiles against these types unmodified. The model checks evidence semantics, not timing. It does not encrypt values, so it models the weaker deployment in which households share a data key; with per-household keys (§3.2 of the paper), the substitutions in D3, D4, and D0 would also fail at decryption.

**Expected output.**

* The honest run prints each reference dataflow hash with `value-independent=yes`: the trusted party's computation gives the same hash on different dummy inputs, as the fixed dataflow graph predicts. It then prints `bills match inputs/2013-07/lcl-billing.out`.
* The attack run writes `dash-model/build/attacks.md` (Table 2) and `attacks.csv`, and exits non-zero if any verdict differs from the expected one. It ends with:

  ```text
  [DASH] verdicts identical across all 2 households: yes
  [DASH] attacks: all as expected
  security: Table 2 matches dash-model/results/attacks.md
  ```

| Row(s) in Table 2 | Attack | Refused by |
|---|---|---|
| A1–A3 | disclose a reading, a partial sum, or an intermediate of the authorized program | dataflow hash |
| B0 | control: B3's code with the true tariff (must be released) | — |
| B1, B2 | run a different computation | dataflow hash |
| B3 | run the authorized program with a forged tariff | dataflow hash |
| C1–C3 | replay an earlier month or round, entirely or for one input | version label |
| D0h, D0 | controls: two households sharing one version label; the honest bill (D0h, not in the paper) and the substitution (D0) are both released | — |
| D1, D2 | drop or reorder inputs | dataflow hash |
| D3, D4 | substitute another household's inputs | version label |
| E1, E2 | present an authorized output against another output's reference | dataflow hash |

### Mutation testing (§7.2, ~2 min)

```bash
make mutation PY=$PY
```

This runs 20,000 trials (seed 2026). Each trial replaces one hashed instruction of the billing program with a different one: another opcode, swapped operands, another recent ciphertext as an operand, a perturbed public constant, or no instruction at all. The table is written to `dash-model/build/mutation.md` and must match `dash-model/results/mutation.md`. The column that matters is *Changed,released*, the outputs whose value the mutation changed but Dash still released. It must be 0 in every row. The run ends with:

```text
[DASH] mutation testing: no manipulated output was released
mutation: matches dash-model/results/mutation.md
```

To run individual steps by hand, see the targets in `dash-model/Makefile` (`test`, `attacks`, `synth-test`, `synth-attacks`, `mutate`), all of which take `INPUT_DIR=` and `PREV_INPUT_DIR=`.

## Performance (§7.3)

The cost of a bill is measured in gem5 with the same billing program, as the VIP-Bench workload `vip-bench/lcl-billing` in this artifact. Its README describes how to generate the July 2013 input, run the native, SE, and Dash configurations, and compute the cost per bill from the expected output in `vip-bench/lcl-billing/results/`.

## Expected checksums

SHA-256 checksums and sizes in our run's `data/data-manifest.txt` (data downloaded in November 2026):

```text
149a6a9c43c622fd0a14b7d11be055665317d3018d9fb7e1043bd51420bfaea5  795722689  LCL-partitioned.zip
8a2eff6dcb737aee96cfa6c357d2947604d7f812896405c2ab5f98433d2cb150     245384  tariffs.xlsx
d0ca5d4692025b77a0d56990c79506e3047f5a3ce114cc03b2dc60e7cdc81c51  942126389  lcl_dtou_2013.csv
```

The filtered CSV holds 18,893,403 readings from 1,117 households. If the London Datastore changes the zip, its checksum will differ, but the filtered CSV should not.

## License and attribution

Code: MIT (see `LICENSE`). BLAKE3 (`dash-model/blake3/`): CC0 1.0 or Apache 2.0. Data: Low Carbon London project, UK Power Networks, "SmartMeter Energy Consumption Data in London Households", London Datastore, CC-BY.
