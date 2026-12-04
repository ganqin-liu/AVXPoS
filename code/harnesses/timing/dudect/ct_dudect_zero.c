/*
 * dudect-style fixed-vs-random timing test of the randomized scalar
 * multiplication kernels of the revision AVX-512IFMA library
 * (revision-20261112/opt-lib/fi @ 9a12bfa, archive libavxpos4_vms8.a).
 *
 * Class 0: fixed 64-bit coefficients (distinct per lane, identical every trace).
 * Class 1: fresh uniformly random 64-bit coefficients every trace.
 * All other inputs (points, messages, DST, n, flags) are fixed.
 * Class labels are a balanced random permutation (randomized interleaving).
 * Input staging is identical for both classes (random values are always drawn,
 * the class value is chosen with a mask, then copied into the same buffer).
 *
 * Statistics follow dudect (Reparaz, Balasch, Verbauwhede 2017): Welch t on the
 * raw cycle counts, on 100 percentile-cropped subsets (threshold quantiles
 * 1-0.5^(10(k+1)/100), estimated from the first measurements), and a
 * second-order (centered-square) test. |t| > THRESHOLD (default 10) = leak.
 *
 * ZERO-DIGIT VARIANT: see GEN0/GEN1 above stage_class().
 * DIAGNOSTIC VARIANT (ct_dudect_diag): adds
 *   CLASSMODE=0 fixed-vs-random (default) | 1 random-vs-random (A/A null test, labels carry no information)
 *   FIXEDSET=0 default fixed coefficients | 1 alternative fixed coefficients
 *   PROBE=N    after each kernel call, time a fixed public dependent-multiply chain of N iterations and
 *              run the same statistics on it (detects class-correlated core-frequency changes)
 *   and reports the statistics at 25%, 50% and 100% of the traces.
 * Usage: ct_dudect <kernel>   kernels: g1_8 g1_4 g1_2 g1_1 g2_8 g2_4 g2_2 g2_1 vms8 ctrl_varlen
 * Env: TRACES (100000) WARMUP (1000) SEED THRESHOLD (10.0) RAW (path; optional raw dump)
 */
#include "blst.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <x86intrin.h>

/* Revision-library entry points (prototypes as in include/ and src/frontend1_compat.h). */
int avxpos4_p1_affine_pmul8(blst_p1 out[8], const blst_p1_affine in[8], const uint8_t *const s[8], size_t nbits);
int avxpos4_p1_affine_pmul4(blst_p1 out[4], const blst_p1_affine in[4], const uint8_t *const s[4], size_t nbits);
int avxpos4_p1_affine_pmul2(blst_p1 out[2], const blst_p1_affine in[2], const uint8_t *const s[2], size_t nbits);
void avxpos4_p1_affine_pmul1_compat(blst_p1 *out, const blst_p1_affine *in, const uint8_t *s, size_t bits);
int avxpos4_p2_affine_pmul_sum8(blst_p2 *out, const blst_p2_affine in[8], const uint8_t *const s[8], size_t nbits);
int avxpos4_p2_affine_pmul_sum4(blst_p2 *out, const blst_p2_affine in[4], const uint8_t *const s[4], size_t nbits);
int avxpos4_p2_affine_pmul_sum2(blst_p2 *out, const blst_p2_affine in[2], const uint8_t *const s[2], size_t nbits);
void avxpos4_p2_affine_pmul1_compat(blst_p2 *out, const blst_p2_affine *in, const uint8_t *s, size_t bits);
int avxpos4_p1_pmul1_mont384(blst_p1 *out, const blst_p1 *in, const uint8_t *s, size_t nbits);
BLST_ERROR avxpos4_vms8_accumulate(blst_pairing *ctx, const blst_p1_affine *pk, size_t pk_grpchk,
                                   const uint8_t *sigs96, size_t sig_grpchk, const uint8_t *msgs32,
                                   const uint8_t *scalars64, size_t n);
void avxpos4_vms8_commit(blst_pairing *ctx);
int avxpos4_vms8_finalverify(const blst_pairing *ctx);

static const uint8_t kDst[] = "BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_";
enum { NMAX = 8 };

typedef enum { K_G1_8, K_G1_4, K_G1_2, K_G1_1, K_G2_8, K_G2_4, K_G2_2, K_G2_1, K_VMS8, K_CTRL } kernel_id;
static const struct { const char *name; kernel_id id; unsigned lanes; const char *target; } kKernels[] = {
    {"g1_8", K_G1_8, 8, "avxpos4_p1_affine_pmul8 -> avxpos4_r52_g1_pmul8 (window 4)"},
    {"g1_4", K_G1_4, 4, "avxpos4_p1_affine_pmul4 -> avxpos4_r52_g1_pmul4 (window 4)"},
    {"g1_2", K_G1_2, 2, "avxpos4_p1_affine_pmul2 -> avxpos4_r52_g1_pmul2_mode (window 4)"},
    {"g1_1", K_G1_1, 1, "avxpos4_p1_affine_pmul1_compat -> avxpos4_r52_g1_pmul1_mode (window 4)"},
    {"g2_8", K_G2_8, 8, "avxpos4_p2_affine_pmul_sum8 -> avxpos4_r52_g2_pmul8 + avxpos4_r52_g2_sum8"},
    {"g2_4", K_G2_4, 4, "avxpos4_p2_affine_pmul_sum4 -> avxpos4_r52_g2_pmul4 + avxpos4_r52_g2_sum4"},
    {"g2_2", K_G2_2, 2, "avxpos4_p2_affine_pmul_sum2 -> avxpos4_r52_g2_pmul2_mode + avxpos4_r52_g2_sum2"},
    {"g2_1", K_G2_1, 1, "avxpos4_p2_affine_pmul1_compat -> avxpos4_r52_g2_pmul1_mode (window 4)"},
    {"vms8", K_VMS8, 8, "avxpos4_vms8_accumulate (n=8, pk_grpchk=0, sig_grpchk=1; Prysm opt_accumulate call)"},
    {"ctrl_varlen", K_CTRL, 1, "POSITIVE CONTROL: avxpos4_p1_pmul1_mont384 with nbits = bit length of the coefficient (deliberately variable-time)"},
};

static volatile uint64_t sink;

static uint64_t splitmix64(uint64_t *s)
{
    uint64_t z = (*s += UINT64_C(0x9e3779b97f4a7c15));
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return z ^ (z >> 31);
}
static size_t env_size(const char *n, size_t d)
{ const char *s = getenv(n); char *e; unsigned long long v; if (!s || !*s) return d; v = strtoull(s, &e, 10); return (e == s || *e || !v) ? d : (size_t)v; }
static double env_double(const char *n, double d)
{ const char *s = getenv(n); char *e; double v; if (!s || !*s) return d; v = strtod(s, &e); return (e == s || *e || v <= 0) ? d : v; }
static uint64_t env_u64(const char *n, uint64_t d)
{ const char *s = getenv(n); char *e; unsigned long long v; if (!s || !*s) return d; v = strtoull(s, &e, 0); return (e == s || *e) ? d : (uint64_t)v; }

static inline uint64_t tsc_begin(void) { _mm_lfence(); uint64_t t = __rdtsc(); _mm_lfence(); return t; }
static inline uint64_t tsc_end(void) { unsigned aux; uint64_t t = __rdtscp(&aux); _mm_lfence(); return t; }

/* Fixed inputs. */
static blst_p1_affine pk[NMAX];
static blst_p1 pk_jac[NMAX];
static blst_p2_affine sig_aff[NMAX];
static uint8_t sigs96[NMAX * 96];
static uint8_t msgs32[NMAX * 32];
static uint8_t fixed64[NMAX * 8];
/* Per-trace buffers. */
static uint8_t staged64[NMAX * 8];
static uint8_t work64[NMAX * 8];
static const uint8_t *work_ptr[NMAX];
static blst_pairing *ctx;
static blst_p1 out1[NMAX];
static blst_p2 out2;

static void le64(uint8_t *o, uint64_t x) { for (int i = 0; i < 8; i++) o[i] = (uint8_t)(x >> (8 * i)); }
static uint64_t rd64(const uint8_t *p) { uint64_t x = 0; for (int i = 7; i >= 0; i--) x = (x << 8) | p[i]; return x; }

static int g_fixedset = 0, g_classmode = 0;
static void prepare_fixed(void)
{
    for (unsigned i = 0; i < NMAX; i++) {
        uint8_t ikm[32];
        blst_scalar sk;
        blst_p1 pkj;
        blst_p2 h, s;
        for (unsigned j = 0; j < 32; j++) ikm[j] = (uint8_t)(0xa0u ^ (i * 0x51u) ^ (j * 0x37u));
        for (unsigned j = 0; j < 32; j++) msgs32[i * 32 + j] = (uint8_t)(0x30u + ((i * 17 + j * 13) & 0xffu));
        blst_keygen(&sk, ikm, sizeof ikm, NULL, 0);
        blst_sk_to_pk_in_g1(&pkj, &sk);
        blst_p1_to_affine(&pk[i], &pkj);
        blst_p1_from_affine(&pk_jac[i], &pk[i]);
        blst_hash_to_g2(&h, msgs32 + i * 32, 32, kDst, sizeof kDst - 1, NULL, 0);
        blst_sign_pk_in_g1(&s, &h, &sk);
        blst_p2_to_affine(&sig_aff[i], &s);
        blst_p2_affine_compress(sigs96 + i * 96, &sig_aff[i]);
        /* Fixed class: distinct per-lane 64-bit values with the top bit set
         * (bit length 64; the positive control relies on this). */
        uint64_t x = UINT64_C(0xd1b54a32d192ed03) ^ ((uint64_t)i * UINT64_C(0x9e3779b97f4a7c15));
        if (g_fixedset == 1) x = UINT64_C(0x8f1bbcdc6ed9eba1) + (uint64_t)i * UINT64_C(0x2545f4914f6cdd1d);
        x |= UINT64_C(1) << 63;
        le64(fixed64 + i * 8, x);
    }
    for (unsigned i = 0; i < NMAX; i++) work_ptr[i] = work64 + i * 8;
}

/* ZERO-DIGIT VARIANT (ct_dudect_zero): each class has its own coefficient generator,
 * selected by GEN0 / GEN1 (defaults fixdef / rnd = the original fixed-vs-random test):
 *   fixdef  default fixed set (top bit set)        fixnz   fixed, no zero signed digit in any window
 *   fixz    fixed, zero-heavy (top bit set, most windows zero)
 *   rnd     uniform random                         rndnz   random, rejection-sampled to have no zero digit
 *   rndtop1 uniform random with bit 63 forced to 1 rndtop0 uniform random with bit 63 forced to 0
 * Signed-window recoding of pmul8.c, window 4, 64-bit coefficient: first digit = bit 63; then for
 * offsets 60,56,...,0 the 5-bit window v = bits [offset-1, offset+3] (bit -1 = 0) gives a zero digit
 * iff v == 0 or v == 31. Both generators run on every trace (identical staging work); the label
 * selects which value is copied into the kernel's buffer. Staging is outside the timed region. */
enum { G_FIXDEF, G_FIXNZ, G_FIXZ, G_RND, G_RNDNZ, G_RNDTOP1, G_RNDTOP0 };
static int parse_gen(const char *v, int d)
{
    if (!v || !*v) return d;
    const char *n[] = {"fixdef","fixnz","fixz","rnd","rndnz","rndtop1","rndtop0"};
    for (int i = 0; i < 7; i++) if (!strcmp(v, n[i])) return i;
    fprintf(stderr, "unknown generator %s\n", v); exit(2);
}
static int g_gen[2] = {G_FIXDEF, G_RND};
static unsigned zero_digits(uint64_t x)
{
    unsigned z = (x >> 63) == 0;
    for (int o = 60; o >= 0; o -= 4) {
        unsigned v = o ? (unsigned)((x >> (o - 1)) & 31u) : (unsigned)((x << 1) & 31u);
        z += (v == 0 || v == 31);
    }
    return z;
}
static uint64_t fixnz64[NMAX], fixz64[NMAX];
static void prepare_gens(void)
{
    uint64_t st = UINT64_C(0x5851f42d4c957f2d);
    for (unsigned i = 0; i < NMAX; i++) {
        uint64_t x; do { x = splitmix64(&st); } while (zero_digits(x) != 0);
        fixnz64[i] = x;
        fixz64[i] = (UINT64_C(1) << 63) | ((uint64_t)(i + 1) << 24);
    }
}
static uint64_t gen_value(int g, unsigned i, uint64_t *rng)
{
    uint64_t r = splitmix64(rng); r |= (uint64_t)(r == 0);
    switch (g) {
    case G_FIXDEF: return rd64(fixed64 + i * 8);
    case G_FIXNZ: return fixnz64[i];
    case G_FIXZ: return fixz64[i];
    case G_RND: return r;
    case G_RNDNZ: while (zero_digits(r) != 0) { r = splitmix64(rng); } return r;
    case G_RNDTOP1: return r | (UINT64_C(1) << 63);
    case G_RNDTOP0: { uint64_t y = r & ~(UINT64_C(1) << 63); return y ? y : 1; }
    }
    return r;
}
static unsigned long long g_zcount[2]; static unsigned long long g_ncount[2];
static void stage_class(int label, unsigned lanes, uint64_t *rng)
{
    int sel = (label | g_classmode) & 1;
    for (unsigned i = 0; i < lanes; i++) {
        uint64_t a = gen_value(g_gen[0], i, rng), b = gen_value(g_gen[1], i, rng);
        uint64_t m = 0 - (uint64_t)sel, x = (b & m) | (a & ~m);
        le64(staged64 + i * 8, x);
        g_zcount[sel] += zero_digits(x); g_ncount[sel] += 1;
    }
    memcpy(work64, staged64, lanes * 8);
}

static size_t g_probe = 0;
static inline uint64_t probe_chain(size_t n)
{
    uint64_t x = UINT64_C(0x243f6a8885a308d3);
    for (size_t i = 0; i < n; i++) { x = x * UINT64_C(0x9e3779b97f4a7c15) + 1; __asm__ volatile("" : "+r"(x)); }
    return x;
}
static unsigned bitlen64(uint64_t x) { return x ? 64u - (unsigned)__builtin_clzll(x) : 0u; }

static inline void pre_call(kernel_id k)
{
    if (k == K_VMS8) blst_pairing_init(ctx, 1, kDst, sizeof kDst - 1);
}

static inline int call_kernel(kernel_id k)
{
    switch (k) {
    case K_G1_8: return avxpos4_p1_affine_pmul8(out1, pk, work_ptr, 64);
    case K_G1_4: return avxpos4_p1_affine_pmul4(out1, pk, work_ptr, 64);
    case K_G1_2: return avxpos4_p1_affine_pmul2(out1, pk, work_ptr, 64);
    case K_G1_1: avxpos4_p1_affine_pmul1_compat(out1, pk, work64, 64); return 0;
    case K_G2_8: return avxpos4_p2_affine_pmul_sum8(&out2, sig_aff, work_ptr, 64);
    case K_G2_4: return avxpos4_p2_affine_pmul_sum4(&out2, sig_aff, work_ptr, 64);
    case K_G2_2: return avxpos4_p2_affine_pmul_sum2(&out2, sig_aff, work_ptr, 64);
    case K_G2_1: avxpos4_p2_affine_pmul1_compat(&out2, sig_aff, work64, 64); return 0;
    case K_VMS8: return avxpos4_vms8_accumulate(ctx, pk, 0, sigs96, 1, msgs32, work64, 8) == BLST_SUCCESS ? 0 : -1;
    case K_CTRL: return avxpos4_p1_pmul1_mont384(out1, pk_jac, work64, bitlen64(rd64(work64)));
    }
    return -1;
}

/* Correctness check against BLST for the current work64 coefficients. */
static int validate(kernel_id k, unsigned lanes)
{
    if (call_kernel(k) != 0) return 0;
    if (k == K_VMS8) {
        avxpos4_vms8_commit(ctx);
        return avxpos4_vms8_finalverify(ctx) == 1;
    }
    if (k == K_G2_8 || k == K_G2_4 || k == K_G2_2 || k == K_G2_1) {
        blst_p2 acc, t, p;
        memset(&acc, 0, sizeof acc);
        for (unsigned i = 0; i < lanes; i++) {
            blst_p2_from_affine(&p, &sig_aff[i]);
            blst_p2_mult(&t, &p, work64 + i * 8, 64);
            blst_p2_add_or_double(&acc, &acc, &t, NULL);
        }
        return blst_p2_is_equal(&acc, &out2);
    }
    for (unsigned i = 0; i < lanes; i++) {
        blst_p1 t;
        blst_p1_mult(&t, &pk_jac[i], work64 + i * 8, 64);
        if (!blst_p1_is_equal(&t, &out1[i])) return 0;
    }
    return 1;
}

typedef struct { double n, mean, m2; } ostat;
static void push(ostat *s, double x) { s->n += 1; double d = x - s->mean; s->mean += d / s->n; s->m2 += d * (x - s->mean); }
static double welch(const ostat *a, const ostat *b)
{
    if (a->n < 2 || b->n < 2) return 0;
    double va = a->m2 / (a->n - 1), vb = b->m2 / (b->n - 1);
    double den = sqrt(va / a->n + vb / b->n);
    return den > 0 ? (a->mean - b->mean) / den : 0;
}
static int cmp_u64(const void *a, const void *b)
{ uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return (x > y) - (x < y); }

typedef struct { double t_raw, t_crop, t_2nd, q; int k; } tres;
static tres analyze(const uint64_t *cyc, const uint8_t *lab, size_t traces)
{
    tres r = {0, 0, 0, 0, -1};
    ostat s[2] = {{0}}, s2[2] = {{0}};
    for (size_t i = 0; i < traces; i++) push(&s[lab[i]], (double)cyc[i]);
    r.t_raw = welch(&s[0], &s[1]);
    for (size_t i = 0; i < traces; i++) { double d = (double)cyc[i] - s[lab[i]].mean; push(&s2[lab[i]], d * d); }
    r.t_2nd = welch(&s2[0], &s2[1]);
    size_t np = traces / 10 < 1000 ? (traces < 1000 ? traces : 1000) : traces / 10;
    uint64_t *srt = malloc(np * sizeof *srt);
    memcpy(srt, cyc, np * sizeof *srt);
    qsort(srt, np, sizeof *srt, cmp_u64);
    for (int k = 0; k < 100; k++) {
        double q = 1.0 - pow(0.5, 10.0 * (double)(k + 1) / 100.0);
        size_t idx = (size_t)(q * (double)np); if (idx >= np) idx = np - 1;
        uint64_t thr = srt[idx];
        ostat c[2] = {{0}};
        for (size_t i = 0; i < traces; i++) if (cyc[i] < thr) push(&c[lab[i]], (double)cyc[i]);
        double t = welch(&c[0], &c[1]);
        if (fabs(t) > fabs(r.t_crop)) { r.t_crop = t; r.k = k; r.q = q; }
    }
    free(srt);
    return r;
}
static void report(const char *what, const uint64_t *cyc, const uint8_t *lab, size_t traces)
{
    size_t parts[3] = {traces / 4, traces / 2, traces};
    for (int p = 0; p < 3; p++) {
        tres r = analyze(cyc, lab, parts[p]);
        double m = fmax(fabs(r.t_raw), fmax(fabs(r.t_crop), fabs(r.t_2nd)));
        printf("%s n=%zu t_raw=%.4f t_crop_max=%.4f (crop %d, q=%.4f) t_2nd=%.4f max_abs_t=%.4f\n", what, parts[p], r.t_raw, r.t_crop, r.k, r.q, r.t_2nd, m);
    }
}
int main(int argc, char **argv)
{
    const char *kname = argc > 1 ? argv[1] : "g1_8";
    int ki = -1;
    for (unsigned i = 0; i < sizeof kKernels / sizeof kKernels[0]; i++) if (!strcmp(kname, kKernels[i].name)) ki = (int)i;
    if (ki < 0) { fprintf(stderr, "unknown kernel %s\n", kname); return 2; }
    const kernel_id kid = kKernels[ki].id;
    const unsigned lanes = kKernels[ki].lanes;
    size_t traces = env_size("TRACES", 100000), warmup = env_size("WARMUP", 1000);
    double threshold = env_double("THRESHOLD", 10.0);
    uint64_t seed = env_u64("SEED", UINT64_C(0xdecafbad12345678));
    uint64_t rng = seed ^ (uint64_t)ki * UINT64_C(0x632be59bd9b4e019);
    const char *raw_path = getenv("RAW");
    g_classmode = (int)env_u64("CLASSMODE", 0); g_fixedset = (int)env_u64("FIXEDSET", 0); g_probe = (size_t)env_u64("PROBE", 0);
    g_gen[0] = parse_gen(getenv("GEN0"), G_FIXDEF); g_gen[1] = parse_gen(getenv("GEN1"), G_RND);

    prepare_fixed(); prepare_gens();
    ctx = malloc(blst_pairing_sizeof());
    uint64_t *cyc = malloc(traces * sizeof *cyc);
    uint8_t *lab = malloc(traces);
    uint64_t *pcy = malloc(traces * sizeof *pcy);
    if (!ctx || !cyc || !lab) { fprintf(stderr, "alloc\n"); return 2; }

    /* Validate both classes (several random draws) against BLST. */
    for (int rep = 0; rep < 4; rep++) for (int c = 0; c < 2; c++) {
        stage_class(c, lanes, &rng); pre_call(kid);
        if (kid != K_CTRL && !validate(kid, lanes)) { fprintf(stderr, "validation failed: kernel=%s class=%d\n", kname, c); return 2; }
    }

    size_t half = traces / 2;
    for (size_t i = 0; i < traces; i++) lab[i] = (uint8_t)(i >= half);
    for (size_t i = traces; i > 1; i--) { size_t j = (size_t)(splitmix64(&rng) % i); uint8_t t = lab[i - 1]; lab[i - 1] = lab[j]; lab[j] = t; }

    for (size_t i = 0; i < warmup; i++) {
        int c = (int)(splitmix64(&rng) & 1);
        stage_class(c, lanes, &rng); pre_call(kid);
        if (call_kernel(kid) != 0) { fprintf(stderr, "warmup call failed\n"); return 2; }
        sink ^= ((const volatile uint8_t *)out1)[0] ^ ((const volatile uint8_t *)&out2)[0];
    }
    time_t t_start = time(NULL);
    for (size_t i = 0; i < traces; i++) {
        stage_class(lab[i], lanes, &rng); pre_call(kid);
        uint64_t a = tsc_begin();
        int rc = call_kernel(kid);
        uint64_t b = tsc_end();
        if (rc != 0) { fprintf(stderr, "call failed at %zu\n", i); return 2; }
        cyc[i] = b - a;
        if (g_probe) { uint64_t c = tsc_begin(); sink ^= probe_chain(g_probe); uint64_t d = tsc_end(); pcy[i] = d - c; }
        sink ^= cyc[i] ^ ((const volatile uint8_t *)out1)[0] ^ ((const volatile uint8_t *)&out2)[0];
    }
    time_t t_end = time(NULL);

    if (raw_path) {
        FILE *f = fopen(raw_path, "wb");
        if (f) { fwrite(cyc, sizeof *cyc, traces, f); fwrite(lab, 1, traces, f); if (g_probe) fwrite(pcy, sizeof *pcy, traces, f); fclose(f); }
    }

    /* Raw first-order test. */
    ostat s[2] = {{0}}, s2[2] = {{0}};
    for (size_t i = 0; i < traces; i++) push(&s[lab[i]], (double)cyc[i]);
    double t_raw = welch(&s[0], &s[1]);
    /* Second-order test (centered squares, dudect). */
    for (size_t i = 0; i < traces; i++) { double d = (double)cyc[i] - s[lab[i]].mean; push(&s2[lab[i]], d * d); }
    double t_2nd = welch(&s2[0], &s2[1]);
    /* Percentile crops: thresholds from the first max(1000, traces/10) measurements (dudect prepare_percentiles). */
    size_t np = traces / 10 < 1000 ? (traces < 1000 ? traces : 1000) : traces / 10;
    uint64_t *srt = malloc(np * sizeof *srt);
    memcpy(srt, cyc, np * sizeof *srt);
    qsort(srt, np, sizeof *srt, cmp_u64);
    double t_crop_max = 0; int k_at = -1; double q_at = 0; uint64_t thr_at = 0; double n_at = 0;
    for (int k = 0; k < 100; k++) {
        double q = 1.0 - pow(0.5, 10.0 * (double)(k + 1) / 100.0);
        size_t idx = (size_t)(q * (double)np); if (idx >= np) idx = np - 1;
        uint64_t thr = srt[idx];
        ostat c[2] = {{0}};
        for (size_t i = 0; i < traces; i++) if (cyc[i] < thr) push(&c[lab[i]], (double)cyc[i]);
        double t = welch(&c[0], &c[1]);
        if (fabs(t) > fabs(t_crop_max)) { t_crop_max = t; k_at = k; q_at = q; thr_at = thr; n_at = c[0].n + c[1].n; }
    }
    /* Medians per class. */
    uint64_t *c0 = malloc(half * sizeof *c0 + 8), *c1 = malloc((traces - half) * sizeof *c1 + 8);
    size_t n0 = 0, n1 = 0;
    for (size_t i = 0; i < traces; i++) { if (lab[i]) c1[n1++] = cyc[i]; else c0[n0++] = cyc[i]; }
    qsort(c0, n0, sizeof *c0, cmp_u64); qsort(c1, n1, sizeof *c1, cmp_u64);

    double tmax = fmax(fabs(t_raw), fmax(fabs(t_crop_max), fabs(t_2nd)));
    printf("kernel=%s\n", kname);
    printf("target=%s\n", kKernels[ki].target);
    printf("lanes=%u coefficient_bits=64 traces=%zu warmup=%zu seed=0x%016llx threshold=%.1f\n", lanes, traces, warmup, (unsigned long long)seed, threshold);
    printf("class0_fixed: n=%.0f mean=%.1f median=%llu var=%.1f\n", s[0].n, s[0].mean, (unsigned long long)c0[n0 / 2], s[0].m2 / (s[0].n - 1));
    printf("class1_random: n=%.0f mean=%.1f median=%llu var=%.1f\n", s[1].n, s[1].mean, (unsigned long long)c1[n1 / 2], s[1].m2 / (s[1].n - 1));
    printf("t_raw=%.4f abs_t_raw=%.4f\n", t_raw, fabs(t_raw));
    printf("t_crop_max=%.4f abs_t_crop_max=%.4f at_crop=%d quantile=%.4f threshold_cycles=%llu samples_kept=%.0f\n", t_crop_max, fabs(t_crop_max), k_at, q_at, (unsigned long long)thr_at, n_at);
    printf("t_second_order=%.4f abs_t_second_order=%.4f\n", t_2nd, fabs(t_2nd));
    printf("max_abs_t=%.4f result=%s\n", tmax, tmax < threshold ? "PASS(no leakage detected)" : "FAIL(leakage detected)");
    printf("classmode=%d fixedset=%d probe_iters=%zu\n", g_classmode, g_fixedset, g_probe);
    printf("gen0=%s gen1=%s mean_zero_digits_per_coeff class0=%.3f class1=%.3f\n", getenv("GEN0") ? getenv("GEN0") : "fixdef", getenv("GEN1") ? getenv("GEN1") : "rnd",
        g_ncount[0] ? (double)g_zcount[0] / g_ncount[0] : 0.0, g_ncount[1] ? (double)g_zcount[1] / g_ncount[1] : 0.0);
    report("kernel", cyc, lab, traces);
    if (g_probe) report("probe ", pcy, lab, traces);
    printf("measure_seconds=%ld sink=%llu\n", (long)(t_end - t_start), (unsigned long long)sink);
    return 0;
}
