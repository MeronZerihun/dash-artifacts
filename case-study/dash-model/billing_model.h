/* billing_model.h -- the deployment roles around the UNMODIFIED billing program.

bench/lcl-billing.cpp is included verbatim (its main() renamed), so the
authorized computation that runs here is the exact source the gem5 runs time.
Its static arrays reading[] / valid[] and compute_bill() are visible in this
translation unit; the cloud loads the meter's ciphertexts into those arrays
and calls compute_bill(), exactly as the benchmark's own main() does after
encrypt_inputs().

Roles:
  Meter (client)  encrypts one household-month: reading[i], valid[i], each
                  bound to its seed hash and to the round label V.
  Trusted party   holds the secret that seeds and labels derive from; computes
                  the reference dataflow hash of each authorized output ONCE
                  per (program variant, month, tariff) by running the program
                  on seed-hashed dummy inputs; issues g = (L_t, V) per round.
  Cloud           untrusted: runs any code on the ciphertexts and asks the
                  enclave to disclose.

Seeds are per input POSITION and shared by every household and month: the meter
sends one ciphertext set, which every authorized program consumes. Labels are
per household per billing period: one Dash round per household-month. */
#ifndef BILLING_MODEL_H
#define BILLING_MODEL_H

#include <iostream>
#include <stdint.h>
#include <stdio.h>
#include "config.h"

#define main lcl_billing_main
#include "bench/lcl-billing.cpp"
#undef main

namespace billing
{
    using namespace dash;

    static const char *TP_SECRET = "trusted-party secret (reproducible artifact)";
    enum Shape { LINEAR = 0, TREE = 1 };
    static const char *SHAPE_NAME[2] = {"linear", "tree"};
    enum Output { DTOU = 0, FLAT, PEAK, HIGH, N_OUT };
    static const char *OUT_NAME[N_OUT] = {"dToU bill", "flat bill", "peak half-hour", "High-band energy"};

    /* One household-month as it arrives at the cloud. */
    struct Ciphertexts
    {
        enc_uint64 reading[N_SLOTS], valid[N_SLOTS];
    };

    inline Hash128 seed_reading(int i) { return derive_seed(TP_SECRET, "lcl-billing", "reading", i); }
    inline Hash128 seed_valid(int i) { return derive_seed(TP_SECRET, "lcl-billing", "valid", i); }
    // nonce > 0: a later/earlier round for the same household-month (e.g. re-billing)
    inline Label round_label(const char *household, const char *period, uint64_t nonce = 0)
    {
        return derive_round_label(TP_SECRET, household, period, nonce);
    }

    /* ---- Meter ---- */
    inline void meter_encrypt(const uint64_t wh[N_SLOTS], const uint64_t ok[N_SLOTS], Label V, Ciphertexts *ct)
    {
        for (int i = 0; i < N_SLOTS; i++)
        {
            ct->reading[i] = Enclave::client_encrypt(wh[i], seed_reading(i), V);
            ct->valid[i] = Enclave::client_encrypt(ok[i], seed_valid(i), V);
        }
    }
    inline void load_into_program(const Ciphertexts &ct)
    {
        for (int i = 0; i < N_SLOTS; i++)
        {
            ::reading[i] = ct.reading[i];
            ::valid[i] = ct.valid[i];
        }
    }
    inline void meter_encrypt_household(int h, Label V, Ciphertexts *ct)
    {
        meter_encrypt(READING_WH[h], VALID[h], V, ct);
    }

    /* ---- Cloud: run the authorized program (or anything else) ---- */
    inline Bill run_billing_program(const Ciphertexts &ct, Shape s)
    {
        load_into_program(ct);   // enc_mov: evidence copied unchanged
        return compute_bill(s == TREE);
    }
    inline const enc_uint64 &output_of(const Bill &b, Output o)
    {
        return o == DTOU ? b.bill_dtou_p : o == FLAT ? b.bill_flat_p : o == PEAK ? b.peak_wh : b.high_wh;
    }

    /* ---- Trusted party ---- */
    struct TrustedParty
    {
        Hash128 Lt[2][N_OUT]; // reference hashes, per shape and output

        /* One-time setup per authorized program: run it on dummy-valued inputs
           carrying the seed hashes. Values do not matter (fixed dataflow). */
        void setup(uint64_t dummy_value = 0)
        {
            static uint64_t wh[N_SLOTS], ok[N_SLOTS];
            for (int i = 0; i < N_SLOTS; i++)
            {
                wh[i] = dummy_value;
                ok[i] = dummy_value & 1;
            }
            static Ciphertexts ct;
            meter_encrypt(wh, ok, round_label("trusted-party", "setup"), &ct);
            for (int s = 0; s < 2; s++)
            {
                Bill b = run_billing_program(ct, (Shape)s);
                for (int o = 0; o < N_OUT; o++)
                    Lt[s][o] = Enclave::dataflow_hash_of(output_of(b, (Output)o));
            }
        }
        Reference issue(Shape s, Output o, Label V) const { return Enclave::make_reference(Lt[s][o], V); }
    };
} // namespace billing

#endif
