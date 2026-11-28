# Dash functional model. Default compiler matches the VM (g++-5, which needs
# -std=c++11 explicitly); override with  make CXX=g++ CC=gcc
CXX := g++-5
CC  := gcc-5
CXXFLAGS := -std=c++11 -O2 -Wall -Wextra -I.
B3FLAGS  := -O2 -DBLAKE3_NO_SSE2 -DBLAKE3_NO_SSE41 -DBLAKE3_NO_AVX2 -DBLAKE3_NO_AVX512 -DBLAKE3_USE_NEON=0
B3OBJ    := build/blake3.o build/blake3_dispatch.o build/blake3_portable.o

# Directory holding lcl_input.h and lcl-billing.out from scripts/lcl_extract.py
# (the top-level Makefile generates inputs/2013-07 and inputs/2013-08)
INPUT_DIR ?= inputs/2013-07

all: build/test_evidence build/honest

# The benchmark and the extraction script are pinned copies of the ones in
# vip-bench/lcl-billing, so the security and gem5 evaluations run identical code.
check-sources:
	sha256sum -c SOURCES.sha256

build/%.o: blake3/%.c | build
	$(CC) $(B3FLAGS) -c $< -o $@
build:
	mkdir -p build

build/test_evidence: tests/test_evidence.cpp dash_evidence.h $(B3OBJ)
	$(CXX) $(CXXFLAGS) $< $(B3OBJ) -o $@

build/honest: honest.cpp billing_model.h dash_evidence.h config.h bench/lcl-billing.cpp $(INPUT_DIR)/lcl_input.h $(B3OBJ)
	$(CXX) $(CXXFLAGS) -Wno-unused-function -I$(INPUT_DIR) $< $(B3OBJ) -o $@

# Unit tests, then the honest rounds diffed against the Python reference bills.
test: check-sources build/test_evidence build/honest
	./build/test_evidence
	./build/honest > build/honest.txt; st=$$?; grep '^\[DASH\]' build/honest.txt; exit $$st
	grep -v '^\[DASH\]' build/honest.txt | diff - $(INPUT_DIR)/lcl-billing.out && echo "bills match $(INPUT_DIR)/lcl-billing.out" 

clean:
	rm -rf build
.PHONY: all test clean check-sources

# Self-test on SYNTHETIC data (no real data needed): generates LCL-format CSVs,
# runs scripts/lcl_extract.py on them, then the full test against July.
PY ?= python3
synth-test:
	mkdir -p build/synth/jul
	$(PY) tests/make_synthetic_lcl.py build/synth
	$(PY) scripts/lcl_extract.py --readings build/synth/synthetic_readings.csv \
	    --tariff build/synth/synthetic_tariff.csv --household SYN000001 \
	    --household SYN000002 --month 2013-07 --out-dir build/synth/jul > /dev/null
	rm -f build/honest
	$(MAKE) INPUT_DIR=build/synth/jul test
.PHONY: synth-test

# ---- Attack harness --------------------------------------------------------
# Optional previous month (same households, same slot count, e.g. Jul -> Aug)
# for the cross-month replay row:  make attacks PREV_INPUT_DIR=inputs/2013-07
PREV_INPUT_DIR ?=
PREV_SYMS := LCL_INPUT_H|N_HOUSEHOLDS|N_SLOTS|N_DAYS|BILLING_MONTH|HOUSEHOLD_ID|N_MISSING|FLAT_PRICE_MP|STANDING_MP_PER_DAY|READING_WH|VALID|PRICE_MP|BAND
ifneq ($(PREV_INPUT_DIR),)
PREV_DEP  := build/prev_input.h
PREV_FLAG := -DHAVE_PREV -Ibuild
endif

build/prev_input.h: $(PREV_INPUT_DIR)/lcl_input.h | build
	sed -E 's/\b($(PREV_SYMS))\b/PREV_\1/g' $< > $@

build/attacks: attacks.cpp billing_model.h dash_evidence.h config.h bench/lcl-billing.cpp $(INPUT_DIR)/lcl_input.h $(PREV_DEP) $(B3OBJ)
	$(CXX) $(CXXFLAGS) -Wno-unused-function -I$(INPUT_DIR) $(PREV_FLAG) $< $(B3OBJ) -o $@

attacks: build/attacks
	./build/attacks | tee build/attacks.md

# Synthetic: target August, replay July.
synth-attacks:
	mkdir -p build/synth/jul build/synth/aug
	$(PY) tests/make_synthetic_lcl.py build/synth
	for m in jul:2013-07 aug:2013-08; do \
	  $(PY) scripts/lcl_extract.py --readings build/synth/synthetic_readings.csv \
	    --tariff build/synth/synthetic_tariff.csv --household SYN000001 \
	    --household SYN000002 --month $${m#*:} --out-dir build/synth/$${m%%:*} > /dev/null; done
	rm -f build/attacks build/prev_input.h
	$(MAKE) INPUT_DIR=build/synth/aug PREV_INPUT_DIR=build/synth/jul attacks
.PHONY: attacks synth-attacks

# ---- Mutation testing ------------------------------------------------------
# Random single-instruction mutations of the billing program; see mutate.cpp.
TRIALS ?= 20000
SEED   ?= 2026
build/mutate: mutate.cpp billing_model.h dash_evidence.h config.h bench/lcl-billing.cpp $(INPUT_DIR)/lcl_input.h $(B3OBJ)
	$(CXX) $(CXXFLAGS) -DDASH_MUTATION -Wno-unused-function -I$(INPUT_DIR) $< $(B3OBJ) -o $@

mutate: build/mutate
	./build/mutate $(TRIALS) $(SEED) | tee build/mutation.md
.PHONY: mutate
