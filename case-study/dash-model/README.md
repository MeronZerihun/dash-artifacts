# lcl-dash-model: functional model of Dash's evidence semantics

Runs the **unmodified** `bench/lcl-billing.cpp` (SHA-256 in `SOURCES.sha256`)
on encrypted values that carry Dash evidence: value + 128-bit dataflow hash
(BLAKE3, truncated) + 64-bit version label. Disclosure goes only through
`Enclave::disclose(x, g)`. This is a semantic model, not a timing model:
it is independent of the gem5 checkout and touches nothing there.

| File | Role |
|---|---|
| `dash_evidence.h` | Evidence types and Table 1 semantics, plus: minted constants (`V_PUB`), ternary CMOV, enc_disclose |
| `config.h` | Maps `VIP_*` macros onto the model (the benchmark includes it as `../config.h`) |
| `billing_model.h` | Meter, trusted party (reference hashes), cloud runner around the benchmark |
| `honest.cpp` | Honest rounds: every household, both reduction shapes, all four outputs |
| `attacks.cpp` | Adversary code on the meter's ciphertexts; paper table (`build/attacks.md`, `build/attacks.csv`); exits 1 on any unexpected verdict |
| `tests/test_evidence.cpp` | Paper Fig. 2 example and label/constant/CMOV/disclose unit tests |
| `blake3/` | BLAKE3 1.5.4 reference C (portable, CC0/Apache-2.0); see `SOURCE.txt` |

## Use
```
make synth-test                               # synthetic data, no real data needed
mkdir -p inputs && cp <bench dir>/lcl_input.h <bench dir>/lcl-billing.out inputs/
make test                                     # real households, diffed vs lcl-billing.out
make synth-attacks                            # attack table on synthetic Jul -> Aug
make attacks INPUT_DIR=inputs/2013-08 PREV_INPUT_DIR=inputs/2013-07   # real data
```
For the real attack run, generate both months for the SAME households (at least 2):
`lcl_extract.py ... --household A --household B --month 2013-07 --out-dir inputs/2013-07`, then the same with
`--month 2013-08 --out-dir inputs/2013-08`. July and August both have 1,488 slots, which the replay row
needs. Without `PREV_INPUT_DIR`, the cross-month row (C1) is omitted and everything else runs.
Defaults: `CXX=g++-5 CC=gcc-5` (C++11), `PY=~/lcl-venv/bin/python`.

`[DASH]` lines report the reference hashes (with a check that they do not depend on
input values), each round's label, and hashed operations per bill by opcode.
Cross-check that count against the Pin tagging of one ENC bill.

# lcl-harm: what raw half-hourly traces reveal (harm demonstration)

1. `build_cache.py lcl_dtou_2013.csv lcl_cache_2013.npz`: one pass (~75 s), ~40 MB cache.
2. `harm.py lcl_cache_2013.npz --tariff <dir>/tariffs.xlsx --lcl-extract <dir with lcl_extract.py> --month 2013-08 --out results`
   (seconds) writes `results/harm_figure.{pdf,png}`, `summary.txt`, `households.csv`.

## Absence rule (one sentence, conservative)
A day is absent-like if at most one half-hour between 07:00 and 23:00 (local time) rises more
than delta Wh above the home's overnight minimum; a multi-day absence is >= 2 consecutive
absent-like days. delta = 60 Wh; `summary.txt` repeats everything for delta = 30, 60, 120.

What the paper claims: (1) the bill-matched pair (panels A/B); (2) the Easter and Christmas
spikes, i.e. the share of homes in a multi-day absence on holiday days vs the same weekdays
1 and 2 weeks either side, at every delta. NOT prevalence: very low consumers produce false
absence days (most in summer), which the same-weekday comparison controls for but a raw
"X% of homes" does not.

## Tests (SYNTHETIC data; code validation only)
`python tests/check_harm.py`: local time vs zoneinfo (both clock changes); planted absences;
perfectly regular routines never flagged; timer loads never cause false absences; the holiday
check sees planted trips AND shows no spike when there are none (null test); bills vs
lcl_extract.py (needs `make synth-test` in ../lcl-dash-model, or DASH_MODEL_DIR set).

## Repeated households (`--allow-repeats`)
By default `scripts/lcl_extract.py` drops repeated household IDs: if the same ID is given twice (with `--household`
or in `--households-file`), only its first occurrence is kept, in the order given. With `--allow-repeats` the
repeats are kept, so the generated `lcl_input.h` (and the expected `lcl-billing.out`) hold the same household's
readings in several positions, and the program bills it once per position, each as its own round.

This exists for one timing diagnostic, not for the security evaluation: the repeated-household run of the paper
(§7.5) bills household MAC003157 in both timed positions, to show that the small cycle difference between the two
timed bills comes from their position in the run, not from the readings. Its binaries and gem5 output are in
`vip-bench/lcl-billing/bin-repeats/` and `results/repeats-results/`. To generate its input from this folder, after `make data`:

```bash
mkdir -p inputs/repeats
~/lcl-venv/bin/python scripts/lcl_extract.py --readings ../data/lcl_dtou_2013.csv --tariff ../data/tariffs.xlsx \
    --household MAC003157 --household MAC003157 --month 2013-07 --allow-repeats --out-dir inputs/repeats
```

The functional model needs no repeated input: `make test` and `make attacks` use two different households.
