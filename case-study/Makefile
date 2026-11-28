# Dash case study: smart-meter billing on Low Carbon London data.
# See README.md. Targets:
#   make synth      check the code on synthetic data (no download needed)
#   make data       download and filter the LCL data into data/
#   make harm       §3.1 and Fig. 2: what half-hourly readings reveal
#   make security   §7.2 and Table 2: disclosure attacks against the billing program
#   make mutation   20,000 random single-instruction mutations of the billing program
#   make all        harm + security
#
# Python 3 with numpy, matplotlib, openpyxl and tzdata:  make PY=/path/to/python
# Compiler: g++-5/gcc-5 by default (the gem5 environment); any C++11 compiler works:
#   make CXX=g++ CC=gcc

PY  ?= python3
CXX ?= g++-5
CC  ?= gcc-5

DATA     := data
READINGS := $(CURDIR)/$(DATA)/lcl_dtou_2013.csv
TARIFF   := $(CURDIR)/$(DATA)/tariffs.xlsx

# 5th- and 95th-percentile households of July 2013 consumption (among households
# with >= 98% of the month's readings), as selected by
# vip-bench/lcl-billing/scripts/make_input.py.
HOUSEHOLDS := MAC002951 MAC003157
# Security runs target August 2013 and replay July 2013 (both have 1,488 half-hours).
PREV_MONTH := 2013-07
MONTH      := 2013-08

MODEL := $(MAKE) -C dash-model PY=$(PY) CXX=$(CXX) CC=$(CC)

.PHONY: all synth data harm security mutation inputs check-data clean
all: harm security

# ---- synthetic self-test ----------------------------------------------------
synth:
	$(MODEL) synth-test
	$(MODEL) synth-attacks
	cd harm && DASH_MODEL_DIR=../dash-model $(PY) tests/check_harm.py

# ---- data ---------------------------------------------------------------------
data:
	scripts/fetch_data.sh --data-dir $(DATA)

check-data:
	@test -f $(READINGS) && test -f $(TARIFF) || \
	  { echo "data missing: run 'make data' first (see README.md)"; exit 1; }

# ---- §3.1 and Fig. 2 -------------------------------------------------------------
harm/lcl_cache_2013.npz: | check-data
	$(PY) harm/build_cache.py $(READINGS) $@

harm: check-data harm/lcl_cache_2013.npz
	cd harm && $(PY) harm.py lcl_cache_2013.npz --tariff $(TARIFF) \
	    --lcl-extract ../dash-model/scripts --month 2013-08 --out build/results
	diff -I '^figure:' harm/build/results/summary.txt harm/results/summary.txt \
	  && cmp harm/build/results/households.csv harm/results/households.csv \
	  && echo "harm: summary and households match harm/results/"

# ---- §7.2 and Table 2 -------------------------------------------------------------
HH_ARGS := $(foreach h,$(HOUSEHOLDS),--household $(h))

inputs: check-data
	for m in $(PREV_MONTH) $(MONTH); do \
	  ( cd dash-model && mkdir -p inputs/$$m && $(PY) scripts/lcl_extract.py --readings $(READINGS) \
	      --tariff $(TARIFF) $(HH_ARGS) --month $$m --out-dir inputs/$$m ) || exit 1; \
	done

security: inputs
	rm -f dash-model/build/honest dash-model/build/attacks dash-model/build/prev_input.h
	$(MODEL) test INPUT_DIR=inputs/$(PREV_MONTH)
	$(MODEL) attacks INPUT_DIR=inputs/$(MONTH) PREV_INPUT_DIR=inputs/$(PREV_MONTH)
	diff dash-model/build/attacks.md dash-model/results/attacks.md \
	  && echo "security: Table 2 matches dash-model/results/attacks.md"

# ---- Mutation testing (20,000 random single-instruction mutations, ~2 min) ----
mutation: inputs
	rm -f dash-model/build/mutate
	$(MODEL) mutate INPUT_DIR=inputs/$(MONTH)
	diff dash-model/build/mutation.md dash-model/results/mutation.md \
	  && echo "mutation: matches dash-model/results/mutation.md"

clean:
	$(MAKE) -C dash-model clean
	rm -rf harm/build dash-model/inputs
