/* dash_evidence.h -- functional (not timing) model of Dash's evidence semantics.

Every encrypted value carries its data value D, a 128-bit dataflow hash L and a
64-bit version label V (paper Fig. 3; the random salt is irrelevant here).
Instructions follow Table 1:
    Dr = Dx op Dy;  Lr = H(Lx || id(op) || Ly);  Vr = (Vx == Vy) ? Vx : V_bot
and enc_disclose(x, g) releases Dx only if Lx == Lg and Vx == Vg.

H is BLAKE3 truncated to 128 bits (the paper's hash engine and hash width).

Two semantics the paper's Table 1 does not spell out, fixed here:
  1. Encrypted constants minted by the program (e.g. `VIP_ENCUINT64 zero = 0`)
     get L = H(CONST || value) and the public label V_PUB. V_PUB is neutral
     in propagation (an operand with V_PUB does not affect Vr) and never
     equals a round label, so a value built only from constants can never be
     disclosed.
  2. CMOV is a three-operand instruction:
         Lr = H(Lc || id(cmov) || Lt || Lf)
     Vr = the common label of the non-public operands, else V_bot.

Each operand is encoded with a one-byte tag (encrypted: tag + 16-byte L;
public plaintext: tag + 8-byte raw value), so public values are "hashed in
as raw values" (paper Section 4.1) without ambiguity.

Model boundary: an encrypted value is an opaque object whose fields only the
"enclave" functions in this header touch. Adversary code may copy, store,
reorder, replay and combine ciphertexts through the instruction set, which
is exactly the paper's threat model; it cannot forge fields (the PRP / AE
assumption of Section 6.1, which this model takes as given rather than
re-implementing a cipher). C++ access control is a modeling convention, not a
security boundary: the harness keeps client, trusted-party and adversary code
in separate, clearly marked functions.

Requires C++11 (g++-5: pass -std=c++11). */
#ifndef DASH_EVIDENCE_H
#define DASH_EVIDENCE_H

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "blake3/blake3.h"

namespace dash
{
    /* ---------------- evidence primitives ---------------- */
    struct Hash128
    {
        uint8_t b[16];
        bool operator==(const Hash128 &o) const { return memcmp(b, o.b, 16) == 0; }
        bool operator!=(const Hash128 &o) const { return !(*this == o); }
        void print(FILE *f) const
        {
            for (int i = 0; i < 16; i++)
                fprintf(f, "%02x", b[i]);
        }
    };

    typedef uint64_t Label;
    static const Label V_BOT = 0; // mismatch marker (paper: V_bottom)
    static const Label V_PUB = 1; // public / minted constants (neutral)
    // Round labels are drawn from [2, 2^64): see is_round_label().
    inline bool is_round_label(Label v) { return v != V_BOT && v != V_PUB; }

    enum OpId : uint8_t
    {
        OP_CONST = 0x01, // program encrypts a public constant
        OP_ADD = 0x10,
        OP_SUB = 0x11,
        OP_MUL = 0x12,
        OP_DIV = 0x13,
        OP_EQ = 0x20,
        OP_NE = 0x21,
        OP_GT = 0x22,
        OP_LT = 0x23,
        OP_GE = 0x24,
        OP_LE = 0x25,
        OP_CMOV = 0x30
    };
    enum OperandTag : uint8_t
    {
        TAG_ENC = 0xE0,
        TAG_PUB = 0x70
    };

    /* Statistics: one entry per hash evaluation, i.e. per non-memory Dash
       instruction. Used to cross-check against the Pin instruction tagging. */
    struct Stats
    {
        uint64_t hashes;
        uint64_t mints;
        uint64_t by_op[256];
    };
    inline Stats &stats()
    {
        static Stats s;
        return s;
    }
    inline void reset_stats() { memset(&stats(), 0, sizeof(Stats)); }

    /* Incremental H(...) with per-operand tags, truncated to 128 bits. */
    class Hasher
    {
        blake3_hasher h;

    public:
        Hasher() { blake3_hasher_init(&h); }
        Hasher &enc(const Hash128 &L)
        {
            uint8_t t = TAG_ENC;
            blake3_hasher_update(&h, &t, 1);
            blake3_hasher_update(&h, L.b, 16);
            return *this;
        }
        Hasher &pub(uint64_t v)
        {
            uint8_t buf[9];
            buf[0] = TAG_PUB;
            for (int i = 0; i < 8; i++)
                buf[1 + i] = (uint8_t)(v >> (8 * i)); // little-endian, fixed
            blake3_hasher_update(&h, buf, 9);
            return *this;
        }
        Hasher &op(OpId o)
        {
            uint8_t b = (uint8_t)o;
            blake3_hasher_update(&h, &b, 1);
            return *this;
        }
        Hash128 done(OpId o)
        {
            Hash128 r;
            blake3_hasher_finalize(&h, r.b, 16);
            stats().hashes++;
            stats().by_op[o]++;
            return r;
        }
    };

    /* Version-label propagation over the non-public operands. */
    inline Label merge(Label a, Label b)
    {
        if (a == V_PUB)
            return b;
        if (b == V_PUB)
            return a;
        return a == b ? a : V_BOT;
    }

#ifdef DASH_MUTATION
    /* Mutation testing (mutate.cpp only; never compiled into the paper's
       honest/attack runs). When armed, the target-th hashed operation of a run
       executes a DIFFERENT instruction, as adversarial software could issue:
       another opcode, swapped operands, an operand replaced by another ciphertext
       the program recently used, a perturbed public constant (c -> 2c+1), or no instruction
       at all (the result register keeps an operand). The enclave computes honest
       evidence for whatever instruction actually executes. */
    namespace mut
    {
        enum Kind { M_OPCODE = 0, M_SWAP, M_SUBST, M_PUBCONST, M_SKIP, N_KINDS };
        static const char *KIND_NAME[N_KINDS] = {"change opcode", "swap operands", "substitute operand",
                                                 "perturb public constant", "skip instruction"};
        struct Raw
        {
            uint64_t d;
            Hash128 L;
            Label V;
        };
        struct State
        {
            bool armed, fired;
            uint64_t count, target, rng;
            Kind kind, applied;
            Raw ring[16];
            unsigned nring, head;
        };
        inline State &st()
        {
            static State s; // zero-initialized: disarmed
            return s;
        }
        inline uint64_t rnd()
        {
            uint64_t &x = st().rng; // xorshift64
            x ^= x << 13;
            x ^= x >> 7;
            x ^= x << 17;
            return x;
        }
        // Counts every hashed operation; true exactly once, at the armed target.
        inline bool hit()
        {
            State &s = st();
            bool h = s.armed && !s.fired && s.count == s.target;
            s.count++;
            if (h)
                s.fired = true;
            return h;
        }
        inline void remember(uint64_t d, const Hash128 &L, Label V)
        {
            State &s = st();
            Raw r;
            r.d = d;
            r.L = L;
            r.V = V;
            s.ring[s.head] = r;
            s.head = (s.head + 1) % 16;
            if (s.nring < 16)
                s.nring++;
        }
        // A recently used ciphertext whose evidence differs from L.
        inline bool pick_other(const Hash128 &L, Raw *out)
        {
            State &s = st();
            for (int tries = 0; tries < 32 && s.nring; tries++)
            {
                const Raw &r = s.ring[rnd() % s.nring];
                if (!(r.L == L))
                {
                    *out = r;
                    return true;
                }
            }
            return false;
        }
        inline OpId other_arith(OpId o)
        {
            static const OpId ops[] = {OP_ADD, OP_SUB, OP_MUL, OP_DIV};
            OpId n;
            do
                n = ops[rnd() % 4];
            while (n == o);
            return n;
        }
        inline OpId other_cmp(OpId o)
        {
            static const OpId ops[] = {OP_EQ, OP_NE, OP_GT, OP_LT, OP_GE, OP_LE};
            OpId n;
            do
                n = ops[rnd() % 6];
            while (n == o);
            return n;
        }
        inline uint64_t arith(OpId o, uint64_t a, uint64_t b)
        {
            switch (o)
            {
            case OP_ADD: return a + b;
            case OP_SUB: return a - b;
            case OP_MUL: return a * b;
            default: return b ? a / b : ~(uint64_t)0; // OP_DIV, as the enclave
            }
        }
        inline bool compare(OpId o, uint64_t a, uint64_t b)
        {
            switch (o)
            {
            case OP_EQ: return a == b;
            case OP_NE: return a != b;
            case OP_GT: return a > b;
            case OP_LT: return a < b;
            case OP_GE: return a >= b;
            default: return a <= b; // OP_LE
            }
        }
    } // namespace mut
#endif

    struct enc_bool;
    struct enc_uint64;
    struct Reference;
    enum Verdict
    {
        DISCLOSED = 0,
        REFUSED_HASH = 1,  // computation-fidelity violation
        REFUSED_LABEL = 2, // input-authenticity violation
        REFUSED_BOTH = 3
    };
    inline const char *verdict_name(Verdict v)
    {
        switch (v)
        {
        case DISCLOSED:
            return "disclosed";
        case REFUSED_HASH:
            return "refused: dataflow hash";
        case REFUSED_LABEL:
            return "refused: version label";
        default:
            return "refused: hash + label";
        }
    }

    /* Friend gateway for the client (meter), trusted party and audit code.
       Defined after the types. */
    struct Enclave;

    /* ---------------- encrypted boolean ---------------- */
    struct enc_bool
    {
    private:
        uint64_t d;
        Hash128 L;
        Label V;
        friend struct Enclave;
        friend struct enc_uint64;
        friend enc_uint64 CMOV(const enc_bool &, const enc_uint64 &, const enc_uint64 &);

    public:
        // No plaintext views of a secret: these fail at compile time, which also
        // proves the program never branches on encrypted data.
        explicit operator bool() const = delete;
        operator uint64_t() const = delete;
        operator int() const = delete;
    };

    /* ---------------- encrypted uint64 ---------------- */
    struct enc_uint64
    {
    private:
        uint64_t d;
        Hash128 L;
        Label V;
        friend struct Enclave;
        friend enc_uint64 CMOV(const enc_bool &, const enc_uint64 &, const enc_uint64 &);

        static enc_uint64 mk(uint64_t d, const Hash128 &L, Label V)
        {
            enc_uint64 r(0, 0);
            r.d = d;
            r.L = L;
            r.V = V;
            return r;
        }
        enc_uint64(int, int) : d(0), V(V_BOT) { memset(L.b, 0, 16); } // raw, internal

        static enc_uint64 binop(OpId o, const enc_uint64 &x, const enc_uint64 &y, uint64_t d)
        {
#ifdef DASH_MUTATION
            if (mut::hit())
                return mut_binop(o, x, y);
            mut::remember(x.d, x.L, x.V);
            mut::remember(y.d, y.L, y.V);
#endif
            return mk(d, Hasher().enc(x.L).op(o).enc(y.L).done(o), merge(x.V, y.V));
        }
        static enc_uint64 binop_pub_r(OpId o, const enc_uint64 &x, uint64_t c, uint64_t d)
        {
#ifdef DASH_MUTATION
            if (mut::hit())
                return mut_pub(o, x, c, true);
            mut::remember(x.d, x.L, x.V);
#endif
            return mk(d, Hasher().enc(x.L).op(o).pub(c).done(o), x.V);
        }
        static enc_uint64 binop_pub_l(OpId o, uint64_t c, const enc_uint64 &y, uint64_t d)
        {
#ifdef DASH_MUTATION
            if (mut::hit())
                return mut_pub(o, y, c, false);
            mut::remember(y.d, y.L, y.V);
#endif
            return mk(d, Hasher().pub(c).op(o).enc(y.L).done(o), y.V);
        }
        static enc_bool cmp(OpId o, const enc_uint64 &x, const enc_uint64 &y, bool d)
        {
#ifdef DASH_MUTATION
            if (mut::hit())
                return mut_cmp(o, x, y);
            mut::remember(x.d, x.L, x.V);
            mut::remember(y.d, y.L, y.V);
#endif
            enc_bool r;
            r.d = d;
            r.L = Hasher().enc(x.L).op(o).enc(y.L).done(o);
            r.V = merge(x.V, y.V);
            return r;
        }
        static enc_bool cmp_pub(OpId o, const enc_uint64 &x, uint64_t c, bool d)
        {
#ifdef DASH_MUTATION
            if (mut::hit())
                return mut_cmp_pub(o, x, c);
            mut::remember(x.d, x.L, x.V);
#endif
            enc_bool r;
            r.d = d;
            r.L = Hasher().enc(x.L).op(o).pub(c).done(o);
            r.V = x.V;
            return r;
        }

#ifdef DASH_MUTATION
        /* The instruction that executes instead of the honest one. Each helper
           computes the value and evidence exactly as the enclave would for that
           instruction. A kind that does not apply to an instruction falls back
           to changing its opcode; mut::st().applied records what was done. */
        static enc_uint64 raw_binop(OpId o, const enc_uint64 &x, const enc_uint64 &y)
        {
            return mk(mut::arith(o, x.d, y.d), Hasher().enc(x.L).op(o).enc(y.L).done(o), merge(x.V, y.V));
        }
        static enc_uint64 raw_pub(OpId o, const enc_uint64 &x, uint64_t c, bool enc_left)
        {
            return enc_left ? mk(mut::arith(o, x.d, c), Hasher().enc(x.L).op(o).pub(c).done(o), x.V)
                            : mk(mut::arith(o, c, x.d), Hasher().pub(c).op(o).enc(x.L).done(o), x.V);
        }
        static enc_bool raw_cmp(OpId o, const enc_uint64 &x, const enc_uint64 &y)
        {
            enc_bool r;
            r.d = mut::compare(o, x.d, y.d);
            r.L = Hasher().enc(x.L).op(o).enc(y.L).done(o);
            r.V = merge(x.V, y.V);
            return r;
        }
        static enc_bool raw_cmp_pub(OpId o, const enc_uint64 &x, uint64_t c, bool enc_left)
        {
            enc_bool r;
            r.d = enc_left ? mut::compare(o, x.d, c) : mut::compare(o, c, x.d);
            r.L = enc_left ? Hasher().enc(x.L).op(o).pub(c).done(o) : Hasher().pub(c).op(o).enc(x.L).done(o);
            r.V = x.V;
            return r;
        }
        static enc_uint64 from_raw(const mut::Raw &r) { return mk(r.d, r.L, r.V); }

        static enc_uint64 mut_binop(OpId o, const enc_uint64 &x, const enc_uint64 &y)
        {
            mut::State &s = mut::st();
            mut::Raw r;
            s.applied = s.kind;
            switch (s.kind)
            {
            case mut::M_SWAP:
                return raw_binop(o, y, x);
            case mut::M_SUBST:
                if (mut::pick_other(x.L, &r))
                    return raw_binop(o, from_raw(r), y);
                break;
            case mut::M_SKIP:
                return x;
            default:
                break;
            }
            s.applied = mut::M_OPCODE;
            return raw_binop(mut::other_arith(o), x, y);
        }
        static enc_uint64 mut_pub(OpId o, const enc_uint64 &x, uint64_t c, bool enc_left)
        {
            mut::State &s = mut::st();
            mut::Raw r;
            s.applied = s.kind;
            switch (s.kind)
            {
            case mut::M_SWAP:
                return raw_pub(o, x, c, !enc_left);
            case mut::M_SUBST:
                if (mut::pick_other(x.L, &r))
                    return raw_pub(o, from_raw(r), c, enc_left);
                break;
            case mut::M_PUBCONST:
                return raw_pub(o, x, 2 * c + 1, enc_left);   // about double: not lost to rounding
            case mut::M_SKIP:
                return x;
            default:
                break;
            }
            s.applied = mut::M_OPCODE;
            return raw_pub(mut::other_arith(o), x, c, enc_left);
        }
        static enc_bool mut_cmp(OpId o, const enc_uint64 &x, const enc_uint64 &y)
        {
            mut::State &s = mut::st();
            mut::Raw r;
            s.applied = s.kind;
            switch (s.kind)
            {
            case mut::M_SWAP:
                return raw_cmp(o, y, x);
            case mut::M_SUBST:
                if (mut::pick_other(x.L, &r))
                    return raw_cmp(o, from_raw(r), y);
                break;
            default:
                break;
            }
            s.applied = mut::M_OPCODE;
            return raw_cmp(mut::other_cmp(o), x, y);
        }
        static enc_bool mut_cmp_pub(OpId o, const enc_uint64 &x, uint64_t c)
        {
            mut::State &s = mut::st();
            mut::Raw r;
            s.applied = s.kind;
            switch (s.kind)
            {
            case mut::M_SWAP:
                return raw_cmp_pub(o, x, c, false);
            case mut::M_SUBST:
                if (mut::pick_other(x.L, &r))
                    return raw_cmp_pub(o, from_raw(r), c, true);
                break;
            case mut::M_PUBCONST:
                return raw_cmp_pub(o, x, 2 * c + 1, true);
            default:
                break;
            }
            s.applied = mut::M_OPCODE;
            return raw_cmp_pub(mut::other_cmp(o), x, c, true);
        }
#endif
        // Division by zero cannot trap on a secret (that would leak it); the
        // enclave returns all-ones, as RISC-V does. The billing program never
        // divides by zero (its denominator is CMOV-guarded).
        static uint64_t div(uint64_t a, uint64_t b) { return b ? a / b : ~(uint64_t)0; }

    public:
        /* Program-side encryption of a PUBLIC constant (enc_uint64 x = 5;).
           Not a way to supply inputs: the result carries V_PUB. */
        enc_uint64() { *this = mint(0); }
        enc_uint64(uint64_t c) { *this = mint(c); }
        static enc_uint64 mint(uint64_t c)
        {
            stats().mints++;
            Hasher h;
            h.pub(c);
            return mk(c, h.done(OP_CONST), V_PUB);
        }

        // enc op enc
        friend enc_uint64 operator+(const enc_uint64 &x, const enc_uint64 &y) { return binop(OP_ADD, x, y, x.d + y.d); }
        friend enc_uint64 operator-(const enc_uint64 &x, const enc_uint64 &y) { return binop(OP_SUB, x, y, x.d - y.d); }
        friend enc_uint64 operator*(const enc_uint64 &x, const enc_uint64 &y) { return binop(OP_MUL, x, y, x.d * y.d); }
        friend enc_uint64 operator/(const enc_uint64 &x, const enc_uint64 &y) { return binop(OP_DIV, x, y, div(x.d, y.d)); }
        // enc op public / public op enc (raw value hashed in)
        friend enc_uint64 operator+(const enc_uint64 &x, uint64_t c) { return binop_pub_r(OP_ADD, x, c, x.d + c); }
        friend enc_uint64 operator-(const enc_uint64 &x, uint64_t c) { return binop_pub_r(OP_SUB, x, c, x.d - c); }
        friend enc_uint64 operator*(const enc_uint64 &x, uint64_t c) { return binop_pub_r(OP_MUL, x, c, x.d * c); }
        friend enc_uint64 operator/(const enc_uint64 &x, uint64_t c) { return binop_pub_r(OP_DIV, x, c, div(x.d, c)); }
        friend enc_uint64 operator+(uint64_t c, const enc_uint64 &y) { return binop_pub_l(OP_ADD, c, y, c + y.d); }
        friend enc_uint64 operator*(uint64_t c, const enc_uint64 &y) { return binop_pub_l(OP_MUL, c, y, c * y.d); }
        // comparisons -> enc_bool (evidence-carrying, as the paper's enc_sleq)
        friend enc_bool operator==(const enc_uint64 &x, const enc_uint64 &y) { return cmp(OP_EQ, x, y, x.d == y.d); }
        friend enc_bool operator!=(const enc_uint64 &x, const enc_uint64 &y) { return cmp(OP_NE, x, y, x.d != y.d); }
        friend enc_bool operator>(const enc_uint64 &x, const enc_uint64 &y) { return cmp(OP_GT, x, y, x.d > y.d); }
        friend enc_bool operator<(const enc_uint64 &x, const enc_uint64 &y) { return cmp(OP_LT, x, y, x.d < y.d); }
        friend enc_bool operator>=(const enc_uint64 &x, const enc_uint64 &y) { return cmp(OP_GE, x, y, x.d >= y.d); }
        friend enc_bool operator<=(const enc_uint64 &x, const enc_uint64 &y) { return cmp(OP_LE, x, y, x.d <= y.d); }
        friend enc_bool operator==(const enc_uint64 &x, uint64_t c) { return cmp_pub(OP_EQ, x, c, x.d == c); }
        friend enc_bool operator>(const enc_uint64 &x, uint64_t c) { return cmp_pub(OP_GT, x, c, x.d > c); }

        explicit operator bool() const = delete;
        operator uint64_t() const = delete;
        operator int() const = delete;
    };

    inline enc_uint64 CMOV(const enc_bool &c, const enc_uint64 &t, const enc_uint64 &f)
    {
#ifdef DASH_MUTATION
        if (mut::hit())
        {
            // Swap the selected operands, substitute one, or skip the select
            // (the destination keeps t); other kinds fall back to swapping.
            mut::State &s = mut::st();
            mut::Raw r;
            const enc_uint64 *tt = &t, *ff = &f;
            enc_uint64 sub = t;
            s.applied = s.kind;
            if (s.kind == mut::M_SKIP)
                return t;
            if (s.kind == mut::M_SUBST && mut::pick_other(t.L, &r))
            {
                sub = enc_uint64::mk(r.d, r.L, r.V);
                tt = &sub;
            }
            else
            {
                s.applied = mut::M_SWAP;
                tt = &f;
                ff = &t;
            }
            Hasher h;
            h.enc(c.L).op(OP_CMOV).enc(tt->L).enc(ff->L);
            return enc_uint64::mk(c.d ? tt->d : ff->d, h.done(OP_CMOV), merge(c.V, merge(tt->V, ff->V)));
        }
        mut::remember(t.d, t.L, t.V);
        mut::remember(f.d, f.L, f.V);
#endif
        Hasher h;
        h.enc(c.L).op(OP_CMOV).enc(t.L).enc(f.L);
        return enc_uint64::mk(c.d ? t.d : f.d, h.done(OP_CMOV), merge(c.V, merge(t.V, f.V)));
    }

    /* ---------------- disclosure reference (the paper's g) ---------------- */
    struct Reference
    {
    private:
        Hash128 L;
        Label V;
        friend struct Enclave;

    public:
        Reference() : V(V_BOT) { memset(L.b, 0, 16); }
    };

    /* ---------------- privileged gateway ----------------
       Only the client (meter), the trusted party and the enclave's disclose
       instruction use these. Adversary code must not call them. */
    struct Enclave
    {
        // Client: encrypt an input bound to its seed hash and the round label.
        static enc_uint64 client_encrypt(uint64_t value, const Hash128 &seed, Label round)
        {
            if (!is_round_label(round))
            {
                fprintf(stderr, "client_encrypt: reserved round label\n");
                abort();
            }
            return enc_uint64::mk(value, seed, round);
        }
        // Trusted party: package a reference hash with the round label.
        static Reference make_reference(const Hash128 &Lt, Label round)
        {
            Reference g;
            g.L = Lt;
            g.V = round;
            return g;
        }
        // Trusted party: read the dataflow hash of a value from its own symbolic
        // (dummy-valued) run of the authorized program. Never applied to live
        // ciphertexts.
        static Hash128 dataflow_hash_of(const enc_uint64 &x) { return x.L; }
        static Label label_of(const enc_uint64 &x) { return x.V; }

        // EVALUATION ONLY: ground truth for the attack table's "would reveal"
        // column. Not part of Dash; adversary code never calls it.
        static uint64_t audit_value(const enc_uint64 &x) { return x.d; }

        // enc_disclose: the only way a plaintext leaves the enclave. The Verdict
        // detail is an evaluation aid; the hardware returns only `err`.
        static Verdict disclose(const enc_uint64 &x, const Reference &g, uint64_t *out)
        {
            bool h = x.L == g.L;
            bool v = x.V == g.V && is_round_label(x.V);
            *out = (h && v) ? x.d : 0;
            return h ? (v ? DISCLOSED : REFUSED_LABEL) : (v ? REFUSED_HASH : REFUSED_BOTH);
        }
    };

    /* Target of VIP_DEC: Dash offers no unconditional decryption. */
    inline uint64_t no_plain_decrypt(const enc_uint64 &)
    {
        fprintf(stderr, "VIP_DEC called: Dash has no plain decrypt; use Enclave::disclose with a reference\n");
        abort();
    }

    /* Seed hashes and round labels, derived from a trusted-party secret so the
       artifact is reproducible (a deployment would draw them at random). */
    inline Hash128 derive_seed(const char *tp_secret, const char *program, const char *input, uint64_t index)
    {
        blake3_hasher h;
        blake3_hasher_init_derive_key(&h, "lcl-dash-model 2026 seed hash");
        blake3_hasher_update(&h, tp_secret, strlen(tp_secret) + 1);
        blake3_hasher_update(&h, program, strlen(program) + 1);
        blake3_hasher_update(&h, input, strlen(input) + 1);
        blake3_hasher_update(&h, &index, sizeof index);
        Hash128 r;
        blake3_hasher_finalize(&h, r.b, 16);
        return r;
    }
    inline Label derive_round_label(const char *tp_secret, const char *household, const char *period, uint64_t nonce)
    {
        blake3_hasher h;
        blake3_hasher_init_derive_key(&h, "lcl-dash-model 2026 round label");
        blake3_hasher_update(&h, tp_secret, strlen(tp_secret) + 1);
        blake3_hasher_update(&h, household, strlen(household) + 1);
        blake3_hasher_update(&h, period, strlen(period) + 1);
        blake3_hasher_update(&h, &nonce, sizeof nonce);
        Label v;
        blake3_hasher_finalize(&h, (uint8_t *)&v, sizeof v);
        return is_round_label(v) ? v : v + 2; // skip the two reserved values
    }
} // namespace dash

#endif
