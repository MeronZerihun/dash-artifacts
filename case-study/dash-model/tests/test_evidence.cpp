/* Unit tests for dash_evidence.h: the paper's Figure 2 example, version-label
   propagation, constant handling and enc_disclose verdicts. */
#include "../dash_evidence.h"
using namespace dash;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

// Independent re-implementation of H for the expected values.
static Hash128 H_bin(const Hash128 &a, OpId o, const Hash128 &b)
{ return Hasher().enc(a).op(o).enc(b).done(o); }
static Hash128 H_pub(const Hash128 &a, OpId o, uint64_t c)
{ return Hasher().enc(a).op(o).pub(c).done(o); }

int main()
{
    const Label V = derive_round_label("test", "hh", "2013-07", 0), V2 = V + 1;
    Hash128 Lx = derive_seed("test", "fig2", "x", 0), Ly = derive_seed("test", "fig2", "y", 0);
    uint64_t out;

    // Figure 2: r = (x + y) * (y + 5)
    enc_uint64 x = Enclave::client_encrypt(3, Lx, V), y = Enclave::client_encrypt(4, Ly, V);
    enc_uint64 t1 = x + y, t2 = y + (uint64_t)5, r = t1 * t2;
    Hash128 Lt1 = H_bin(Lx, OP_ADD, Ly);               // Fig. 2d line 1
    Hash128 Lt2 = H_pub(Ly, OP_ADD, 5);                // line 2: constant hashed in raw
    Hash128 Lr = H_bin(Lt1, OP_MUL, Lt2);              // line 3
    CHECK(Enclave::dataflow_hash_of(r) == Lr);
    CHECK(Enclave::label_of(r) == V);                  // Fig. 2e
    Reference g = Enclave::make_reference(Lr, V);
    CHECK(Enclave::disclose(r, g, &out) == DISCLOSED && out == 63);

    // Intermediate values are refused (computation fidelity).
    CHECK(Enclave::disclose(t1, g, &out) == REFUSED_HASH && out == 0);
    CHECK(Enclave::disclose(x, g, &out) == REFUSED_HASH);
    // Operand order matters: (y + x) is a different dataflow.
    CHECK(Enclave::disclose((y + x) * t2, g, &out) == REFUSED_HASH);
    // A different public constant changes the hash.
    CHECK(Enclave::disclose(t1 * (y + (uint64_t)6), g, &out) == REFUSED_HASH);

    // Input from another round: label becomes V_bot, hash unchanged.
    enc_uint64 x_old = Enclave::client_encrypt(3, Lx, V2);
    enc_uint64 r_mix = (x_old + y) * t2;
    CHECK(Enclave::label_of(r_mix) == V_BOT);
    CHECK(Enclave::disclose(r_mix, g, &out) == REFUSED_LABEL);
    // Whole computation replayed from the other round: label V2 != V.
    enc_uint64 y_old = Enclave::client_encrypt(4, Ly, V2);
    CHECK(Enclave::disclose((x_old + y_old) * (y_old + (uint64_t)5), g, &out) == REFUSED_LABEL);

    // Minted constants are neutral in propagation and never disclosable alone.
    enc_uint64 zero = 0, k = enc_uint64::mint(7);
    CHECK(Enclave::label_of(zero) == V_PUB);
    CHECK(Enclave::label_of(x + zero) == V);
    CHECK(Enclave::label_of(k * zero) == V_PUB);
    Reference gk = Enclave::make_reference(Enclave::dataflow_hash_of(k), V);
    CHECK(Enclave::disclose(k, gk, &out) == REFUSED_LABEL);

    // CMOV hashes all three operands; label merges over all of them.
    enc_uint64 m = CMOV(x > y, x, y);
    Hasher hc; Hash128 Lc = H_bin(Lx, OP_GT, Ly);
    CHECK(Enclave::dataflow_hash_of(m) == hc.enc(Lc).op(OP_CMOV).enc(Lx).enc(Ly).done(OP_CMOV));
    CHECK(Enclave::label_of(m) == V);
    CHECK(Enclave::label_of(CMOV(x > y, x_old, y)) == V_BOT);
    Reference gm = Enclave::make_reference(Enclave::dataflow_hash_of(m), V);
    CHECK(Enclave::disclose(m, gm, &out) == DISCLOSED && out == 4);
    // CMOV with swapped arms computes min instead of max: refused.
    CHECK(Enclave::disclose(CMOV(x > y, y, x), gm, &out) == REFUSED_HASH);

    printf("%s (%d failure%s)\n", fails ? "TESTS FAILED" : "all evidence tests passed", fails, fails == 1 ? "" : "s");
    return fails != 0;
}
