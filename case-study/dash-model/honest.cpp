/* honest.cpp -- the honest Dash round for every household in lcl_input.h:
   meter encrypts, cloud runs the unmodified billing program (both reduction
   shapes), the enclave discloses the four authorized outputs against the
   trusted party's references.

   stdout: bill lines in exactly the format of lcl-billing.out (diffable);
           diagnostic lines start with "[DASH]". Exit status 1 on any refusal,
           shape mismatch or value-dependence of the reference hashes. */
#include "billing_model.h"
using namespace billing;

int main()
{
    int bad = 0;
    TrustedParty tp, tp_other;
    tp.setup(0);
    tp_other.setup(987654321);   // different dummy values -> must not matter
    for (int s = 0; s < 2; s++)
        for (int o = 0; o < N_OUT; o++)
        {
            printf("[DASH] reference %-6s %-17s L_t=", SHAPE_NAME[s], OUT_NAME[o]);
            tp.Lt[s][o].print(stdout);
            bool same = tp.Lt[s][o] == tp_other.Lt[s][o];
            printf("  value-independent=%s\n", same ? "yes" : "NO");
            bad |= !same;
        }

    static Ciphertexts ct;
    for (int h = 0; h < N_HOUSEHOLDS; h++)
    {
        Label V = round_label(HOUSEHOLD_ID[h], BILLING_MONTH);
        meter_encrypt_household(h, V, &ct);
        uint64_t val[2][N_OUT];
        for (int s = 0; s < 2; s++)
        {
            reset_stats();
            Bill b = run_billing_program(ct, (Shape)s);
            const Stats &st = stats();
            printf("[DASH] household=%s month=%s shape=%s V=%016llx hashed_ops=%llu "
                   "(add=%llu mul=%llu div=%llu eq=%llu gt=%llu cmov=%llu) mints=%llu\n",
                   HOUSEHOLD_ID[h], BILLING_MONTH, SHAPE_NAME[s], (unsigned long long)V,
                   (unsigned long long)st.hashes, (unsigned long long)st.by_op[OP_ADD],
                   (unsigned long long)st.by_op[OP_MUL], (unsigned long long)st.by_op[OP_DIV],
                   (unsigned long long)st.by_op[OP_EQ], (unsigned long long)st.by_op[OP_GT],
                   (unsigned long long)st.by_op[OP_CMOV], (unsigned long long)st.mints);
            for (int o = 0; o < N_OUT; o++)
            {
                Verdict v = Enclave::disclose(output_of(b, (Output)o), tp.issue((Shape)s, (Output)o, V), &val[s][o]);
                if (v != DISCLOSED)
                {
                    printf("[DASH] ERROR %s %s: %s\n", SHAPE_NAME[s], OUT_NAME[o], verdict_name(v));
                    bad = 1;
                }
            }
        }
        for (int o = 0; o < N_OUT; o++)
            if (val[0][o] != val[1][o])
            {
                printf("[DASH] ERROR shape mismatch for %s, %s\n", HOUSEHOLD_ID[h], OUT_NAME[o]);
                bad = 1;
            }
        printf("LCL household: %s  month: %s  slots: %d  missing: %d\n", HOUSEHOLD_ID[h], BILLING_MONTH, N_SLOTS, N_MISSING[h]);
        printf("dToU bill (pence): %lu\n", (unsigned long)val[0][DTOU]);
        printf("Flat-tariff bill (pence): %lu\n", (unsigned long)val[0][FLAT]);
        printf("Peak half-hour (Wh): %lu\n", (unsigned long)val[0][PEAK]);
        printf("High-band energy (Wh): %lu\n", (unsigned long)val[0][HIGH]);
    }
    printf("[DASH] honest rounds: %s\n", bad ? "FAILED" : "all disclosures released, both shapes agree");
    return bad;
}
