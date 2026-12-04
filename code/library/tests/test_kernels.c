#include "avxpos4.h"
#include <inttypes.h>
#include <stdio.h>
#include <gmp.h>
#include <stdlib.h>
#include <string.h>

#define MAX_WORDS 128
#define CANARY UINT64_C(0x9381736254abcdef)
#define SEED 20261003UL

static mpz_t p, twice_p, ri;
static uint64_t checks;

static void die(const avxpos4_kernel *k, const char *why, unsigned lane,
                unsigned component, unsigned test)
{
    fprintf(stderr, "FAIL %s: %s lane=%u component=%u test=%u\n",
            k ? k->name : "boundary", why, lane, component, test);
    exit(1);
}

static void decode(mpz_t x, const uint64_t *a, const avxpos4_kernel *k,
                   unsigned lane, unsigned component)
{
    mpz_set_ui(x, 0);
    for (int i = 7; i >= 0; --i) {
        uint64_t word = a[avxpos4_word(k, lane, component, (unsigned)i)];
        if (word >> k->radix)
            die(k, "unnormalized output digit", lane, component, (unsigned)i);
        mpz_mul_2exp(x, x, k->radix);
        mpz_add_ui(x, x, word);
    }
}

static void encode(uint64_t *a, const avxpos4_kernel *k, unsigned lane,
                   unsigned component, const mpz_t x)
{
    mpz_t v;
    mpz_init_set(v, x);
    for (unsigned i = 0; i < 8; ++i) {
        a[avxpos4_word(k, lane, component, i)] =
            mpz_get_ui(v) & ((UINT64_C(1) << k->radix) - 1);
        mpz_fdiv_q_2exp(v, v, k->radix);
    }
    if (mpz_sgn(v))
        die(k, "test input overflow", lane, component, 0);
    mpz_clear(v);
}

static void expected(mpz_t e0, mpz_t e1, const uint64_t *a, const uint64_t *b,
                     const avxpos4_kernel *k, unsigned lane)
{
    mpz_t a0, a1, b0, b1, t;
    mpz_inits(a0, a1, b0, b1, t, NULL);
    if (!strcmp(k->operation, "sqr"))
        b = a;
    decode(a0, a, k, lane, 0);
    decode(b0, b, k, lane, 0);
    mpz_mul(e0, a0, b0);
    mpz_set_ui(e1, 0);
    if (k->components == 2) {
        decode(a1, a, k, lane, 1);
        decode(b1, b, k, lane, 1);
        mpz_mul(t, a1, b1);
        mpz_sub(e0, e0, t);
        mpz_mul(e1, a0, b1);
        mpz_mul(t, a1, b0);
        mpz_add(e1, e1, t);
    }
    mpz_mul(e0, e0, ri);
    mpz_mod(e0, e0, p);
    mpz_mul(e1, e1, ri);
    mpz_mod(e1, e1, p);
    mpz_clears(a0, a1, b0, b1, t, NULL);
}

static void verify(const uint64_t *out, const uint64_t *a, const uint64_t *b,
                   const avxpos4_kernel *k, unsigned test)
{
    unsigned char used[MAX_WORDS] = {0};
    mpz_t e0, e1, v;
    mpz_inits(e0, e1, v, NULL);
    for (unsigned lane = 0; lane < k->instances; ++lane) {
        expected(e0, e1, a, b, k, lane);
        for (unsigned c = 0; c < k->components; ++c) {
            for (unsigned j = 0; j < 8; ++j) used[avxpos4_word(k,lane,c,j)] = 1;
            decode(v, out, k, lane, c);
            if (mpz_cmp(v, twice_p) >= 0)
                die(k, "output is not <2p", lane, c, test);
            mpz_mod(v, v, p);
            if (mpz_cmp(v, c ? e1 : e0)) {
                gmp_fprintf(stderr, "actual=%Zx expected=%Zx\n", v, c ? e1 : e0);
                die(k, "GMP residue mismatch", lane, c, test);
            }
            ++checks;
        }
    }
    for (unsigned j = 0; j < k->words; ++j)
        if (!used[j] && out[j] != 0) die(k, "nonzero sparse output slot", 0, 0, j);
    mpz_clears(e0, e1, v, NULL);
}

static void edge(mpz_t x, unsigned index, unsigned multiple, unsigned radix)
{
    switch (index % 16) {
    case 0: mpz_set_ui(x, 0); break;
    case 1: mpz_set_ui(x, 1); break;
    case 2: mpz_sub_ui(x, p, 1); break;
    case 3: mpz_set(x, p); break;
    case 4: mpz_add_ui(x, p, 1); break;
    case 5: mpz_mul_ui(x, p, multiple); mpz_sub_ui(x, x, 1); break;
    case 6: mpz_mul_ui(x, p, multiple); mpz_sub_ui(x, x, 2); break;
    case 7: mpz_mul_ui(x, p, multiple/2); break;
    default:
        /* Runs of full low limbs exercise half-sum carry and IFMA bit 52. */
        mpz_set_ui(x, 1);
        mpz_mul_2exp(x, x, (index % 7 + 1) * radix);
        mpz_sub_ui(x, x, 1);
        break;
    }
}

/* For Q=beta^4, construct an input whose low/high four-limb half-sum
 * has the requested carry bit. Sparse carry=1 has residual zero;
 * dense cases exercise long runs of full lower digits. All are <p. */
static void half_sum_edge(mpz_t x, unsigned carry, unsigned dense, unsigned radix)
{
    mpz_set_ui(x, 1);
    if (dense && !carry) {
        mpz_mul_2exp(x, x, 3*radix);
        mpz_sub_ui(x, x, 1);
        mpz_mul_2exp(x, x, 4*radix); /* beta^7-Q: carry=0 */
    } else {
        mpz_mul_2exp(x, x, dense ? 7*radix : 4*radix+carry);
        mpz_sub_ui(x, x, 1); /* Q-1, 2Q-1, or beta^7-1 */
    }
}

static void test_kernel(const avxpos4_kernel *k, gmp_randstate_t rng, unsigned random_cases)
{
    uint64_t a[MAX_WORDS], b[MAX_WORDS], saved[MAX_WORDS];
    /* Poison ignored storage lanes; they are not arithmetic inputs. */
    memset(a, 0xa5, sizeof(a));
    memset(b, 0x5a, sizeof(b));
    _Alignas(64) uint64_t buffer[MAX_WORDS+2];
    uint64_t *out = buffer + 1; /* deliberately not aligned to a vector */
    mpz_t bound, value;
    mpz_inits(bound, value, NULL);
    mpz_set_ui(ri, 1);
    mpz_mul_2exp(ri, ri, 8*k->radix);
    if (!mpz_invert(ri, ri, p))
        abort();
    /* Joint cases, not just independent component-edge permutations:
     * full Fp2 zero; near-max square real numerator; near-max Longa real;
     * nested outer/inner half-sums; every component near the lazy limit. */
    unsigned joint_cases = 6 + (k->radix == 52 && k->components == 1 ? 8 : 0);
    for (unsigned n = 0; n < joint_cases; ++n) {
        for (unsigned lane = 0; lane < k->instances; ++lane) {
            for (unsigned c = 0; c < k->components; ++c) {
                if (n >= 6) {
                    /* Four (carry_a,carry_b) pairs, differing across lanes,
                     * in both sparse and dense half-sum residual cases. */
                    unsigned bits = (n-6+lane) & 3;
                    half_sum_edge(value, bits & 1, (n-6)/4, k->radix);
                    encode(a, k, lane, c, value);
                    half_sum_edge(value, bits >> 1, (n-6)/4, k->radix);
                    encode(b, k, lane, c, value);
                    continue;
                }
                if (n == 5) mpz_set(value, p);
                else if (n == 0 || (n == 2 && c == 1)) mpz_set_ui(value, 0);
                else if (n == 1 && c == 1) mpz_mul_ui(value, p, 8);
                else if (n == 3) {
                    mpz_set_ui(value, 1);
                    mpz_mul_2exp(value, value, 7*k->radix);
                    mpz_sub_ui(value, value, 1);
                } else { mpz_mul_ui(value, p, 16); mpz_sub_ui(value, value, 1); }
                encode(a, k, lane, c, value);
                if (n != 3 && n != 5) { mpz_mul_ui(value, p, 16); mpz_sub_ui(value, value, 1); }
                encode(b, k, lane, c, value);
            }
        }
        buffer[0] = buffer[k->words+1] = CANARY;
        k->run(out, a, b);
        verify(out, a, b, k, n);
        if (n == 5 && (!strcmp(k->layout,"fp2_2x4x1") || !strcmp(k->layout,"fp2_1x4x2"))) {
            /* Each independent REDC of p^2 is p; post-reduction mixing
             * must turn both p-p and p+p-2p into exact zero. */
            for (unsigned j = 0; j < k->words; ++j)
                if (out[j]) die(k,"post-reduction exact zero",0,0,j);
        }
        memcpy(out, a, k->words*sizeof(*out));
        k->run(out, out, b);
        verify(out, a, b, k, n);
        memcpy(out, b, k->words*sizeof(*out));
        k->run(out, a, out);
        verify(out, a, b, k, n);
        memcpy(out, a, k->words*sizeof(*out));
        k->run(out, out, out);
        verify(out, a, a, k, n);
        if (buffer[0] != CANARY || buffer[k->words+1] != CANARY)
            die(k, "joint boundary buffer overrun", 0, 0, n);
    }
    for (unsigned multiple = 2; multiple <= 16; multiple *= 2) {
        mpz_mul_ui(bound, p, multiple);
        for (unsigned n = 0; n < 64 + random_cases; ++n) {
            for (unsigned c = 0; c < k->components; ++c) {
                for (unsigned lane = 0; lane < k->instances; ++lane) {
                    if (n < 64) edge(value, n+3*lane+5*c, multiple, k->radix);
                    else mpz_urandomm(value, rng, bound);
                    mpz_mod(value, value, bound);
                    encode(a, k, lane, c, value);
                    if (n < 64) edge(value, n/4+5*lane+7*c, multiple, k->radix);
                    else mpz_urandomm(value, rng, bound);
                    mpz_mod(value, value, bound);
                    encode(b, k, lane, c, value);
                }
            }
            buffer[0] = buffer[k->words+1] = CANARY;
            memset(out, 0x5a, k->words*sizeof(*out));
            k->run(out, a, !strcmp(k->operation, "sqr") ? NULL : b);
            verify(out, a, b, k, n);
            if (buffer[0] != CANARY || buffer[k->words+1] != CANARY)
                die(k, "output buffer overrun", 0, 0, n);
            memcpy(out, a, k->words*sizeof(*out));
            k->run(out, out, b);
            verify(out, a, b, k, n);
            memcpy(out, b, k->words*sizeof(*out));
            k->run(out, a, out);
            verify(out, a, b, k, n);
            memcpy(out, a, k->words*sizeof(*out));
            k->run(out, out, out);
            verify(out, a, a, k, n);
            if (buffer[0] != CANARY || buffer[k->words+1] != CANARY)
                die(k, "alias buffer overrun", 0, 0, n);
        }
    }
    /* A Montgomery-domain dependent chain, with every result checked. */
    for (unsigned c = 0; c < k->components; ++c) {
        for (unsigned lane = 0; lane < k->instances; ++lane) {
            mpz_set_ui(value, 17+lane+11*c);
            mpz_mul_2exp(value, value, 8*k->radix);
            mpz_mod(value, value, p);
            encode(a, k, lane, c, value);
            mpz_add_ui(value, value, 123+lane);
            mpz_mod(value, value, p);
            encode(b, k, lane, c, value);
        }
    }
    for (unsigned n = 0; n < 512; ++n) {
        memcpy(saved, a, k->words*sizeof(*a));
        k->run(a, a, b);
        verify(a, saved, b, k, n);
    }
    mpz_clears(bound, value, NULL);
}

static void test_boundary(gmp_randstate_t rng)
{
    uint64_t in[8][6], out[8][6], wide[64];
    mpz_t x, y, factor;
    mpz_inits(x, y, factor, NULL);
    for (unsigned radix = 51; radix <= 52; ++radix) {
        avxpos4_kernel layout = {.radix=radix, .instances=8, .components=1};
        mpz_set_ui(factor, 1);
        mpz_mul_2exp(factor, factor, 8*radix-384);
        for (unsigned n = 0; n < 128; ++n) {
            for (unsigned lane = 0; lane < 8; ++lane) {
                if (n < 16) edge(x, n+lane, 2, radix);
                else mpz_urandomm(x, rng, p);
                mpz_mod(x, x, p);
                memset(in[lane], 0, sizeof(in[lane]));
                mpz_export(in[lane], NULL, -1, sizeof(uint64_t), 0, 0, x);
            }
            if (avxpos4_from_mont384(wide, in, radix)) abort();
            for (unsigned lane = 0; lane < 8; ++lane) {
                mpz_import(x, 6, -1, sizeof(uint64_t), 0, 0, in[lane]);
                mpz_mul(x, x, factor);
                mpz_mod(x, x, p);
                decode(y, wide, &layout, lane, 0);
                if (mpz_cmp(y, twice_p) >= 0) die(NULL, "import range", lane, 0, n);
                mpz_mod(y, y, p);
                if (mpz_cmp(x, y)) die(NULL, "import factor", lane, 0, n);
                ++checks;
            }
            if (avxpos4_to_mont384(out, wide, radix)) abort();
            if (memcmp(in, out, sizeof(in))) die(NULL, "round trip", 0, 0, n);
        }
    }
    if (avxpos4_from_mont384(wide, in, 48) != -1 ||
        avxpos4_to_mont384(out, wide, 48) != -1)
        die(NULL, "unsupported radix accepted", 0, 0, 0);
    mpz_clears(x, y, factor, NULL);
}

int main(int argc, char **argv)
{
    unsigned random_cases = 128;
    const char *filter = NULL;
    if (argc > 1) random_cases = (unsigned)strtoul(argv[1], NULL, 10);
    if (argc > 2) filter = argv[2];
    if (!avxpos4_cpu_supports_ifma()) {
        fprintf(stderr, "SKIP: AVX-512IFMA/F/DQ/VL required\n");
        return 77;
    }
    mpz_inits(p, twice_p, ri, NULL);
    mpz_set_str(p, "1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab", 16);
    mpz_mul_ui(twice_p, p, 2);
    gmp_randstate_t rng;
    gmp_randinit_mt(rng);
    gmp_randseed_ui(rng, SEED);
    printf("seed=%lu random_cases_per_tier=%u tiers=2,4,8,16 chain=512\n", SEED, random_cases);
    size_t completed = 0, native = 0, adapters = 0;
    for (size_t i = 0; i < avxpos4_kernel_count; ++i) {
        const avxpos4_kernel *k = &avxpos4_kernels[i];
        if (filter && !strstr(k->name, filter)) continue;
        test_kernel(k, rng, random_cases);
        ++completed;
        if (!strcmp(k->implementation_kind, "native")) ++native;
        else ++adapters;
        printf("PASS %s\n", k->name);
        fflush(stdout);
    }
    if (!completed) {
        fprintf(stderr, "No kernels match the requested filter\n");
        return 2;
    }
    test_boundary(rng);
    printf("PASS: %zu kernels (native=%zu, adapter=%zu), %" PRIu64 " checked lane/components; Montgomery boundaries PASS\n", completed, native, adapters, checks);
    gmp_randclear(rng);
    mpz_clears(p, twice_p, ri, NULL);
    return 0;
}
