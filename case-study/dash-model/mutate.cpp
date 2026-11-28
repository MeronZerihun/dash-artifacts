/* mutate.cpp -- mutation testing of Dash's dataflow hash on the billing program.

   Complements the hand-written attacks of Table 2 (attacks.cpp) with random
   ones. Each trial runs the unmodified billing program for one household-month,
   but at one uniformly chosen hashed operation the adversary issues a different
   instruction (see dash_evidence.h, namespace mut): another opcode, swapped
   operands, an operand replaced by another ciphertext of the same round, a
   perturbed public constant, or no instruction at all. The enclave computes
   honest evidence for what actually executes. All four outputs are then
   presented to enc_disclose against their references.

   For every output, the trial is classified by whether the mutation changed
   the output's value and whether the enclave released it. The security
   property is that no output is ever released with a value other than the
   honest one; the program exits 1 if that happens.

   Usage: build/mutate [TRIALS] [SEED]      (defaults: 20000, 2026)
   Built with -DDASH_MUTATION; see the Makefile's `mutate` target. */
#ifndef DASH_MUTATION
#error "build with -DDASH_MUTATION (make mutate)"
#endif
#include <stdlib.h>
#include "billing_model.h"
using namespace billing;

struct Counts
{
    uint64_t trials, outputs;
    uint64_t refused_changed;   // value changed by the mutation, refused: attack caught
    uint64_t refused_same;      // value unchanged, but dataflow changed: refused anyway
    uint64_t released_same;     // output does not depend on the mutated instruction
    uint64_t released_changed;  // SECURITY FAILURE
};

static void add(Counts &a, const Counts &b)
{
    a.trials += b.trials;
    a.outputs += b.outputs;
    a.refused_changed += b.refused_changed;
    a.refused_same += b.refused_same;
    a.released_same += b.released_same;
    a.released_changed += b.released_changed;
}

static void row(const char *name, const Counts &c)
{
    printf("| %-24s | %7llu | %8llu | %15llu | %16llu | %14llu | %10llu |\n", name,
           (unsigned long long)c.trials, (unsigned long long)c.outputs,
           (unsigned long long)c.refused_changed, (unsigned long long)c.refused_same,
           (unsigned long long)c.released_same, (unsigned long long)c.released_changed);
}

int main(int argc, char **argv)
{
    uint64_t trials = argc > 1 ? strtoull(argv[1], 0, 10) : 20000;
    uint64_t seed = argc > 2 ? strtoull(argv[2], 0, 10) : 2026;

    TrustedParty tp;
    tp.setup(0);

    // Honest runs: reference values and the number of hashed operations per shape.
    static Ciphertexts ct[N_HOUSEHOLDS];
    Label V[N_HOUSEHOLDS];
    uint64_t honest[N_HOUSEHOLDS][2][N_OUT], n_ops[2] = {0, 0};
    mut::State &ms = mut::st();
    for (int h = 0; h < N_HOUSEHOLDS; h++)
    {
        V[h] = round_label(HOUSEHOLD_ID[h], BILLING_MONTH);
        meter_encrypt_household(h, V[h], &ct[h]);
        for (int s = 0; s < 2; s++)
        {
            ms.armed = false;
            ms.count = 0;
            Bill b = run_billing_program(ct[h], (Shape)s);
            n_ops[s] = ms.count;
            for (int o = 0; o < N_OUT; o++)
                if (Enclave::disclose(output_of(b, (Output)o), tp.issue((Shape)s, (Output)o, V[h]), &honest[h][s][o]) != DISCLOSED)
                {
                    fprintf(stderr, "honest run refused: %s %s %s\n", HOUSEHOLD_ID[h], SHAPE_NAME[s], OUT_NAME[o]);
                    return 2;
                }
        }
    }

    Counts by_kind[mut::N_KINDS];
    memset(by_kind, 0, sizeof by_kind);
    ms.rng = seed ? seed : 1;
    for (uint64_t t = 0; t < trials; t++)
    {
        int h = (int)(t % N_HOUSEHOLDS);
        Shape s = (Shape)(mut::rnd() % 2);
        ms.kind = (mut::Kind)(mut::rnd() % mut::N_KINDS);
        ms.target = mut::rnd() % n_ops[s];
        ms.count = 0;
        ms.nring = ms.head = 0;
        ms.fired = false;
        ms.armed = true;
        Bill b = run_billing_program(ct[h], s);
        ms.armed = false;
        if (!ms.fired)
        {
            fprintf(stderr, "trial %llu: mutation did not fire\n", (unsigned long long)t);
            return 2;
        }

        Counts &c = by_kind[ms.applied];
        c.trials++;
        for (int o = 0; o < N_OUT; o++)
        {
            const enc_uint64 &out = output_of(b, (Output)o);
            uint64_t got;
            Verdict v = Enclave::disclose(out, tp.issue(s, (Output)o, V[h]), &got);
            bool changed = Enclave::audit_value(out) != honest[h][s][o];
            c.outputs++;
            if (v == DISCLOSED)
            {
                if (got != honest[h][s][o])
                {
                    c.released_changed++;
                    printf("[DASH] FAILURE: trial %llu (%s, %s, %s, op %llu) released %llu instead of %llu\n",
                           (unsigned long long)t, HOUSEHOLD_ID[h], SHAPE_NAME[s], OUT_NAME[o],
                           (unsigned long long)ms.target, (unsigned long long)got,
                           (unsigned long long)honest[h][s][o]);
                }
                else
                    c.released_same++;
            }
            else if (changed)
                c.refused_changed++;
            else
                c.refused_same++;
        }
    }

    printf("Mutation testing: %llu trials (seed %llu), %d households, %s; "
           "%llu (linear) and %llu (tree) hashed operations per bill.\n\n",
           (unsigned long long)trials, (unsigned long long)seed, N_HOUSEHOLDS, BILLING_MONTH,
           (unsigned long long)n_ops[0], (unsigned long long)n_ops[1]);
    printf("| %-24s | %7s | %8s | %15s | %16s | %14s | %10s |\n", "Mutation", "Trials", "Outputs",
           "Changed,refused", "Same,refused", "Same,released", "Changed,released");
    printf("|%s|%s|%s|%s|%s|%s|%s|\n", "--------------------------", "---------", "----------",
           "-----------------", "------------------", "----------------", "------------");
    Counts total;
    memset(&total, 0, sizeof total);
    for (int k = 0; k < mut::N_KINDS; k++)
    {
        row(mut::KIND_NAME[k], by_kind[k]);
        add(total, by_kind[k]);
    }
    row("all", total);
    printf("\nChanged/Same: whether the mutation changed the output's value. Same,released: the\n"
           "output does not depend on the mutated instruction. Changed,released must be 0.\n");
    printf("[DASH] mutation testing: %s\n",
           total.released_changed ? "FAILED: an output was released with a manipulated value"
                                  : "no manipulated output was released");
    return total.released_changed ? 1 : 0;
}
