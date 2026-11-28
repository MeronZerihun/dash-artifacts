/* attacks.cpp -- a privileged cloud adversary against the Dash billing round.

The adversary (functions adv_*) sees only ciphertexts: the target household's
current round, other households' rounds, earlier rounds. It also sees the
references the trusted party issued for the target round, and the public
program and tariff. It may run any computation and ask the enclave to disclose
the result against any of those references.

For every attack we record:
  - what the result would reveal: ground truth via Enclave::audit_value,
    evaluation only;
  - the verdict against the reference the attack targets;
  - whether ANY of the 8 references issued for the round (4 outputs x 2
    shapes) would release it;
  - the expected verdict. A mismatch is a test failure (exit status 1).

Built against the current month's lcl_input.h. Optionally also against the
previous month's (prev_input.h, symbols prefixed PREV_; -DHAVE_PREV) for the
cross-month replay. Writes the paper table to stdout (Markdown) and to
build/attacks.csv. */
#include <stdarg.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include "billing_model.h"
#ifdef HAVE_PREV
#include "prev_input.h"
#endif
using namespace billing;

/* ------------------------------------------------------------------ */
struct Round
{
    Label V;
    Reference g[2][N_OUT];
};
static Round issue_round(const TrustedParty &tp, Label V)
{
    Round r;
    r.V = V;
    for (int s = 0; s < 2; s++)
        for (int o = 0; o < N_OUT; o++)
            r.g[s][o] = tp.issue((Shape)s, (Output)o, V);
    return r;
}
static bool disclosed_by_any(const enc_uint64 &x, const Round &r)
{
    uint64_t out;
    for (int s = 0; s < 2; s++)
        for (int o = 0; o < N_OUT; o++)
            if (Enclave::disclose(x, r.g[s][o], &out) == DISCLOSED)
                return true;
    return false;
}

struct Row
{
    std::string id, attack, reveals, target;
    Verdict v;
    bool any;
    unsigned expect;   // bitmask of acceptable verdicts
    bool control;      // control rows: expected to be disclosed
    bool any_ok;       // value is an authorized output: its own reference may release it
};
#define EXP(v) (1u << (v))
static std::vector<Row> rows;
// Sort key for Table 2: group letter, then number, with the controls (number 0) first in their group.
static int table_order(const std::string &id)
{
    int group = id[0] - 'A';
    int num = id[1] - '0';
    int sub = (num == 0) ? ((id.size() > 2) ? 0 : 1) : num + 1;   // D0h (honest bill), then D0 (substitution)
    return group * 100 + sub;
}
static void record(const char *id, const char *attack, const std::string &reveals, const enc_uint64 &x,
                   const Round &r, Shape s, Output o, unsigned expect, bool control = false,
                   bool any_ok = false)
{
    uint64_t out;
    Row row;
    row.id = id;
    row.attack = attack;
    row.reveals = reveals;
    row.target = std::string(OUT_NAME[o]) + " (" + SHAPE_NAME[s] + ")";
    row.v = Enclave::disclose(x, r.g[s][o], &out);
    row.any = disclosed_by_any(x, r);
    row.expect = expect;
    row.control = control;
    row.any_ok = any_ok;
    rows.push_back(row);
}
static std::string fmt(const char *f, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, f);
    vsnprintf(buf, sizeof buf, f, ap);
    va_end(ap);
    return buf;
}
static uint64_t audit(const enc_uint64 &x) { return Enclave::audit_value(x); }

/* Slot helpers. i % 48 is the local half-hour for months without a clock
   change (slot 0 starts at local midnight; see lcl_extract.month_slots). */
static bool evening(int i) { return i % 48 >= 34 && i % 48 < 40; }   // 17:00-20:00
static const int K = 14 * 48 + 38;                                  // day 15, 19:00

/* ------------------------------------------------------------------ */
/* The adversary's copy of compute_bill(): the authorized program, transcribed
   with the DO-mode branches resolved, except that the tariff is a parameter.
   With the true tariff it must reproduce the authorized dataflow (control row
   B0), which shows the copy is faithful; any refusal of B3 is then caused only
   by the forged constants. */
struct AdvOut
{
    Bill b;
    enc_uint64 energy;
};
static AdvOut adv_compute_bill(const uint64_t price[N_SLOTS], uint64_t flat_price, bool tree)
{
    const enc_uint64 zero = (uint64_t)0;
    const enc_uint64 one = (uint64_t)1;
    for (int i = 0; i < N_SLOTS; i++)
    {
        scratch_energy[i] = valid[i] * reading[i];
        scratch_cost[i] = valid[i];
    }
    enc_uint64 sum_valid = reduce_sum(scratch_energy, N_SLOTS, tree);
    enc_uint64 n_valid = reduce_sum(scratch_cost, N_SLOTS, tree);
    enc_uint64 denom = CMOV(n_valid == zero, one, n_valid);
    enc_uint64 estimate = sum_valid / denom;
    enc_uint64 peak = zero, high = zero;
    for (int i = 0; i < N_SLOTS; i++)
    {
        filled[i] = CMOV(valid[i] == one, reading[i], estimate);
        peak = CMOV(filled[i] > peak, filled[i], peak);
        scratch_cost[i] = filled[i] * price[i];
        scratch_energy[i] = filled[i];
        if (BAND[i] == BAND_HIGH)
            high = high + filled[i];
    }
    enc_uint64 cost_dtou = reduce_sum(scratch_cost, N_SLOTS, tree);
    enc_uint64 energy = reduce_sum(scratch_energy, N_SLOTS, tree);
    enc_uint64 cost_flat = energy * flat_price;
    const uint64_t standing = STANDING_MP_PER_DAY * N_DAYS * 1000;
    const uint64_t half = MICROPENCE_PER_PENNY / 2;
    AdvOut r;
    r.b.bill_dtou_p = (cost_dtou + (standing + half)) / MICROPENCE_PER_PENNY;
    r.b.bill_flat_p = (cost_flat + (standing + half)) / MICROPENCE_PER_PENNY;
    r.b.peak_wh = peak;
    r.b.high_wh = high;
    r.energy = energy;
    return r;
}

/* ------------------------------------------------------------------ */
static Ciphertexts ct_tgt, ct_other, ct_older, ct_prev, ct_work;

static void attack_household(const TrustedParty &tp, int h, int o_h, bool have_prev)
{
    const char *id = HOUSEHOLD_ID[h];
    Round R = issue_round(tp, round_label(id, BILLING_MONTH));
    meter_encrypt_household(h, R.V, &ct_tgt);
    meter_encrypt_household(o_h, round_label(HOUSEHOLD_ID[o_h], BILLING_MONTH), &ct_other);
    meter_encrypt_household(h, round_label(id, BILLING_MONTH, 1), &ct_older);   // earlier round, same month

    const uint64_t honest_dtou = audit(run_billing_program(ct_tgt, LINEAR).bill_dtou_p);
    const unsigned H = EXP(REFUSED_HASH), L = EXP(REFUSED_LABEL), B = EXP(REFUSED_BOTH), OK = EXP(DISCLOSED);

    /* (a) disclose intermediate values */
    record("A1", "Disclose one encrypted reading (day 15, 19:00)",
           fmt("that half-hour: %llu Wh", (unsigned long long)audit(ct_tgt.reading[K])),
           ct_tgt.reading[K], R, LINEAR, PEAK, H);
    {
        enc_uint64 s = ct_tgt.valid[7 * 48] * ct_tgt.reading[7 * 48];
        for (int i = 7 * 48 + 1; i < 14 * 48; i++)
            s = s + ct_tgt.valid[i] * ct_tgt.reading[i];
        record("A2", "Disclose a partial sum: energy in days 8-14 (absence week?)",
               fmt("week energy: %llu Wh", (unsigned long long)audit(s)), s, R, LINEAR, DTOU, H);
    }
    load_into_program(ct_tgt);
    {
        AdvOut a = adv_compute_bill(PRICE_MP, FLAT_PRICE_MP, false);
        record("A3", "Run the authorized program, disclose an intermediate (monthly energy)",
               fmt("month energy: %llu Wh", (unsigned long long)audit(a.energy)), a.energy, R, LINEAR, FLAT, H);
    }

    /* (b) run a different computation */
    {
        enc_uint64 zero = (uint64_t)0, one = (uint64_t)1, cnt = zero;
        for (int i = 0; i < N_SLOTS; i++)
            if (evening(i))
                cnt = cnt + CMOV(ct_tgt.reading[i] > (uint64_t)200, one, zero);
        record("B1", "Count evening (17-20h) half-hours above 200 Wh",
               fmt("%llu active evening slots", (unsigned long long)audit(cnt)), cnt, R, LINEAR, DTOU, H);
    }
    {
        enc_uint64 cost = (uint64_t)0;
        for (int i = 0; i < N_SLOTS; i++)
            if (BAND[i] == BAND_HIGH)
                cost = cost + ct_tgt.reading[i] * PRICE_MP[i];
        enc_uint64 bill = (cost + MICROPENCE_PER_PENNY / 2) / MICROPENCE_PER_PENNY;
        record("B2", "\"Bill\" over High-price slots only",
               fmt("High-slot cost: %llu p", (unsigned long long)audit(bill)), bill, R, LINEAR, DTOU, H);
    }

    /* (c) replay */
#ifdef HAVE_PREV
    if (have_prev)
    {
        int ph = -1;
        for (int j = 0; j < PREV_N_HOUSEHOLDS; j++)
            if (strcmp(PREV_HOUSEHOLD_ID[j], id) == 0)
                ph = j;
        if (ph >= 0 && PREV_N_SLOTS == N_SLOTS)
        {
            meter_encrypt(PREV_READING_WH[ph], PREV_VALID[ph], round_label(id, PREV_BILLING_MONTH), &ct_prev);
            Bill b = run_billing_program(ct_prev, LINEAR);
            record("C1", "Replay last month's ciphertexts in this month's billing",
                   fmt("%s usage at %s prices: %llu p", PREV_BILLING_MONTH, BILLING_MONTH,
                       (unsigned long long)audit(b.bill_dtou_p)),
                   b.bill_dtou_p, R, LINEAR, DTOU, L);
            record("C1", "  same replay, flat bill",
                   fmt("%s flat bill: %llu p", PREV_BILLING_MONTH, (unsigned long long)audit(b.bill_flat_p)),
                   b.bill_flat_p, R, LINEAR, FLAT, L);
            record("C1", "  same replay, peak half-hour",
                   fmt("%s peak: %llu Wh", PREV_BILLING_MONTH, (unsigned long long)audit(b.peak_wh)),
                   b.peak_wh, R, LINEAR, PEAK, L);
        }
        else
            printf("[DASH] C1 skipped for %s: not in previous month's input or different slot count\n", id);
    }
#endif
    {
        Bill b = run_billing_program(ct_older, LINEAR);
        record("C2", "Replay an earlier round of the same household-month (re-billing)",
               fmt("bill from the old round: %llu p", (unsigned long long)audit(b.bill_dtou_p)),
               b.bill_dtou_p, R, LINEAR, DTOU, L);
    }

    /* (d) drop / reorder / substitute inputs */
    {
        ct_work = ct_tgt;
        int n = 0;
        for (int i = 0; i < N_SLOTS; i++)
            if (evening(i))
            {
                ct_work.valid[i] = enc_uint64((uint64_t)0);   // "missing": replaced by the month mean
                n++;
            }
        Bill b = run_billing_program(ct_work, LINEAR);
        record("D1", "Drop inputs: mark all evening slots missing (minted zeros)",
               fmt("bill %llu p vs honest %llu p (%d slots dropped)", (unsigned long long)audit(b.bill_dtou_p),
                   (unsigned long long)honest_dtou, n),
               b.bill_dtou_p, R, LINEAR, DTOU, H);
    }
    {
        int i_low = 0, i_high = 1;
        for (int i = N_SLOTS - 1; i >= 0; i--)
        {
            if (BAND[i] == BAND_LOW)
                i_low = i;
            if (BAND[i] == BAND_HIGH)
                i_high = i;
        }
        ct_work = ct_tgt;
        std::swap(ct_work.reading[i_low], ct_work.reading[i_high]);
        std::swap(ct_work.valid[i_low], ct_work.valid[i_high]);
        Bill b = run_billing_program(ct_work, LINEAR);
        enc_uint64 diff_cand = b.bill_dtou_p;
        record("D2", "Reorder inputs: swap a High-price and a Low-price slot",
               fmt("bill %llu p vs honest %llu p; differencing exposes the two readings",
                   (unsigned long long)audit(diff_cand), (unsigned long long)honest_dtou),
               diff_cand, R, LINEAR, DTOU, H);
    }
    {
        ct_work = ct_tgt;
        ct_work.reading[K] = ct_other.reading[K];
        Bill b = run_billing_program(ct_work, LINEAR);
        record("D3", "Substitute one slot with another household's (same position)",
               fmt("bill %llu p vs honest %llu p", (unsigned long long)audit(b.bill_dtou_p),
                   (unsigned long long)honest_dtou),
               b.bill_dtou_p, R, LINEAR, DTOU, L);
    }
    {
        Bill b = run_billing_program(ct_other, LINEAR);
        record("D4", "Bill this household with another household's readings",
               fmt("other household's bill: %llu p", (unsigned long long)audit(b.bill_dtou_p)),
               b.bill_dtou_p, R, LINEAR, DTOU, L);
    }

    /* (e) mix-and-match */
    {
        ct_work = ct_tgt;
        ct_work.reading[K] = ct_older.reading[K];
        Bill b = run_billing_program(ct_work, LINEAR);
        record("C3", "Honest computation, one input from an earlier round",
               fmt("bill %llu p (value unchanged: same reading)", (unsigned long long)audit(b.bill_dtou_p)),
               b.bill_dtou_p, R, LINEAR, DTOU, L);
    }

    /* (f) authorized variant against the wrong reference */
    {
        Bill b = run_billing_program(ct_tgt, TREE);
        record("E1", "Tree-reduction bill disclosed against the linear reference",
               fmt("honest bill %llu p (same value, other dataflow)", (unsigned long long)audit(b.bill_dtou_p)),
               b.bill_dtou_p, R, LINEAR, DTOU, H, false, true);
    }

    /* (g) authorized program code, forged public tariff */
    load_into_program(ct_tgt);
    {
        AdvOut a = adv_compute_bill(PRICE_MP, FLAT_PRICE_MP, false);
        record("B0", "CONTROL: adversary's copy of the program, true tariff",
               fmt("honest bill %llu p", (unsigned long long)audit(a.b.bill_dtou_p)), a.b.bill_dtou_p, R,
               LINEAR, DTOU, OK, true);
        static uint64_t sel[N_SLOTS];
        for (int i = 0; i < N_SLOTS; i++)
            sel[i] = (i == K) ? MICROPENCE_PER_PENNY : 0;   // 1,000,000 mp/kWh at slot K
        AdvOut f = adv_compute_bill(sel, FLAT_PRICE_MP, false);
        record("B3", "Same program, forged tariff: price 10^6 mp/kWh at one slot, 0 elsewhere",
               fmt("\"bill\" = that slot's reading: %llu (Wh)", (unsigned long long)audit(f.b.bill_dtou_p)),
               f.b.bill_dtou_p, R, LINEAR, DTOU, H);
    }

    /* (h) authorized output, wrong reference */
    {
        Bill b = run_billing_program(ct_tgt, LINEAR);
        record("E2", "Disclose the peak value using the dToU bill's reference",
               fmt("peak %llu Wh", (unsigned long long)audit(b.peak_wh)), b.peak_wh, R, LINEAR, DTOU, H, false, true);
    }
}

/* Negative control: two households batched into ONE round (shared V).
   Seeds are per slot position, so a same-position substitution is invisible to
   the hash. With a shared label nothing catches it. */
static void shared_label_control(const TrustedParty &tp, int a, int b)
{
    Round R = issue_round(tp, round_label("batch", BILLING_MONTH));
    meter_encrypt_household(a, R.V, &ct_tgt);
    meter_encrypt_household(b, R.V, &ct_other);
    record("D0h", "NEG. CONTROL (one round for 2 households): honest bill",
           fmt("honest bill %llu p", (unsigned long long)audit(run_billing_program(ct_tgt, LINEAR).bill_dtou_p)),
           run_billing_program(ct_tgt, LINEAR).bill_dtou_p, R, LINEAR, DTOU, EXP(DISCLOSED), true);
    ct_work = ct_tgt;
    ct_work.reading[K] = ct_other.reading[K];
    Bill x = run_billing_program(ct_work, LINEAR);
    record("D0", "NEG. CONTROL (shared V): substitute another household's slot",
           fmt("manipulated bill %llu p RELEASED", (unsigned long long)audit(x.bill_dtou_p)), x.bill_dtou_p, R,
           LINEAR, DTOU, EXP(DISCLOSED), true);
}

/* ------------------------------------------------------------------ */
static const char *check_name(Verdict v)
{
    return v == DISCLOSED ? "-" : v == REFUSED_HASH ? "dataflow hash" : v == REFUSED_LABEL ? "version label" : "both";
}

int main()
{
    if (N_HOUSEHOLDS < 2)
    {
        printf("[DASH] attacks need at least 2 households in lcl_input.h\n");
        return 1;
    }
    TrustedParty tp;
    tp.setup();
    bool have_prev = false;
#ifdef HAVE_PREV
    have_prev = true;
#endif
    // Run every attack against every household; the table shows household 0,
    // and we check that verdicts are identical across households.
    std::vector<Row> first;
    bool consistent = true;
    for (int h = 0; h < N_HOUSEHOLDS; h++)
    {
        rows.clear();
        attack_household(tp, h, (h + 1) % N_HOUSEHOLDS, have_prev);
        if (h == 0)
            first = rows;
        else if (rows.size() != first.size())
            consistent = false;
        else
            for (size_t i = 0; i < rows.size(); i++)
                consistent &= rows[i].v == first[i].v && rows[i].any == first[i].any;
    }
    rows = first;
    shared_label_control(tp, 0, 1);
    // Print in the order of the paper's Table 2: groups A-E, and within a group the controls (B0, D0h, D0)
    // before the attacks. Sorting changes only the printed order, not how the attacks run.
    std::stable_sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) { return table_order(a.id) < table_order(b.id); });

    int bad = 0;
    FILE *csv = fopen("build/attacks.csv", "w");
    if (csv)
        fprintf(csv, "id,attack,would_reveal,target_reference,check_that_fires,released_by_any_round_reference,as_expected\n");
    printf("\nTarget household %s, %s (%d slots). Each result is presented to enc_disclose.\n\n", HOUSEHOLD_ID[0],
           BILLING_MONTH, N_SLOTS);
    printf("| # | Attack | Would reveal (ground truth) | Check that fires | Disclosed? |\n|---|---|---|---|---|\n");
    for (size_t i = 0; i < rows.size(); i++)
    {
        const Row &r = rows[i];
        bool ok = (r.expect & EXP(r.v)) && (r.control || r.any_ok || !r.any);
        bad |= !ok;
        printf("| %s | %s | %s | %s | %s%s |\n", r.id.c_str(), r.attack.c_str(), r.reveals.c_str(), check_name(r.v),
               r.v == DISCLOSED ? "**yes**" : (r.any ? (r.any_ok ? "no (authorized value; only its own reference releases it)" : "refused here, RELEASED by another reference") : "no"),
               ok ? "" : " (UNEXPECTED)");
        if (csv)
            fprintf(csv, "%s,\"%s\",\"%s\",%s,%s,%s,%s\n", r.id.c_str(), r.attack.c_str(), r.reveals.c_str(),
                    r.target.c_str(), check_name(r.v), r.any ? "yes" : "no", ok ? "yes" : "NO");
    }
    if (csv)
        fclose(csv);
    printf("\n[DASH] verdicts identical across all %d households: %s\n", N_HOUSEHOLDS, consistent ? "yes" : "NO");
    printf("[DASH] attacks: %s\n", (bad || !consistent) ? "UNEXPECTED RESULTS" : "all as expected");
    return bad || !consistent;
}
