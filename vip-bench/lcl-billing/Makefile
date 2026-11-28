# Same structure as the other VIP-Bench benchmarks:
#   make MODE=na|do|enc clean build test
#
# One executable runs all billing measurements for the households and month in
# lcl_input.h (generate it with scripts/lcl_extract.py).
#
# ---- Reduction shapes ------------------------------------------------
# Your launcher's existing flag still works:
#   make MODE=enc               -> runs BOTH shapes in one executable (recommended)
#   make MODE=enc REDUCE=tree   -> tree only
#   make MODE=enc REDUCE=linear -> linear only
REDUCE ?=
ifeq ($(REDUCE),tree)
RUN_LINEAR := 0
RUN_TREE   := 1
else ifeq ($(REDUCE),linear)
RUN_LINEAR := 1
RUN_TREE   := 0
else
RUN_LINEAR ?= 1
RUN_TREE   ?= 1
endif
# -------------------------------------------------------------------------

LOCAL_CFLAGS= -I../common -I. -DRUN_LINEAR=$(RUN_LINEAR) -DRUN_TREE=$(RUN_TREE)
LOCAL_LIBS=

PROG=lcl-billing
OBJS=lcl-billing.o ../common/utils.o

include ../config.mk
include ../Makefile

lcl-billing.o: lcl_input.h Makefile

# Timing lines ([LCL] ...) vary by machine, so they are excluded from the check.
test: $(TARGET_EXE)
	-$(TARGET_SIM) ./$(TARGET_EXE) | grep -v '^\[LCL\]' > FOO
	$(TARGET_DIFF) FOO lcl-billing.out
	rm -f FOO