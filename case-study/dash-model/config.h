/* config.h for the Dash functional model: maps VIP-Bench's macros onto
   dash_evidence.h. Lives one directory above bench/lcl-billing.cpp, which
   includes it as "../config.h", so the benchmark source compiles unmodified. */
#ifndef CONFIG_DASH_MODEL_H
#define CONFIG_DASH_MODEL_H

#include <stdio.h>
#include "dash_evidence.h"

#define VIP_INIT
#define VIP_ENCUINT64 dash::enc_uint64
#define VIP_ENCBOOL dash::enc_bool
#define VIP_CMOV(P, A, B) dash::CMOV((P), (A), (B))
/* Dash has no unconditional decrypt: only enc_disclose with a reference.
   The benchmark's own disclose() still compiles (the harness never calls it),
   but any call aborts. */
#define VIP_DEC(X) dash::no_plain_decrypt(X)
/* Like the ENC configuration, the model requires the data-oblivious path. */
#define VIP_DO_MODE

#endif
