/* Schedule and window benchmark for the optimized implementation (opt), paper revision (experiment 1b).
 *
 * Part M (paper Fig. miller-loop-paths): cost per pair of each Miller-loop path at n = 1..16, plus the production
 * scheduler (r52_miller_scheduled, the grouping inherited from the submitted scheduler):
 *   narrow : r52_miller_narrow on chunks of at most 3 pairs, chunk products combined with r52_fp12_mul_layout
 *            (the narrow kernel accepts n <= 3)
 *   w2/w4/w8: r52_miller_2/4/8 on all n pairs (padded lanes)
 *   sched  : r52_miller_scheduled(n)
 * Every path's output is checked once against blst (final exponentiation of the exported product == blst GT).
 * Part W (paper Fig. scalar-window-selection): native R52 scalar multiplication, 64-bit scalars (the VMS random
 * coefficients), width 1/2/4/8, G1/G2, window 3..6, row scan; inputs converted to the native layout outside the
 * timed loop. Each (width, group, window) is checked once against blst_p{1,2}_mult before timing.
 * Timer/warm-up: t13_common.h (cpuid;rdtsc;cpuid around ITER calls, warm-up max(200, ITER/10)), as the paper's
 * test_lowlevel_bench / test_millerloop_batch_bench. Output CSV:
 *   M,<path>,<n>,<round>,<iters>,<tsc_per_call>     W,<width>,<group>,<window>,<round>,<iters>,<tsc_per_call>
 * Usage: sched_bench [--check] [--iter N] [--rounds R]   (--iter applies to W; M uses N/4)
 * Environment: SCHED_NMIN/SCHED_NMAX (default 1/16, max 64) set the Miller n range; the 2-way and 4-way kernels
 * accept at most 16 pairs and are skipped above it. SCHED_WINDOW=0 skips part W. */
#include "pb_common.h"
#include "avxpos4_point1.h"
#include "avxpos4_point2.h"
#include "avxpos4_point4.h"
#include "avxpos4_jacobian8.h"
#include "pairing_r52_internal.h"

int r52_miller_scheduled(r52_fp12 *out, const blst_p2_affine *q, const blst_p1_affine *p, size_t n);
int avxpos4_r52_g1_pmul1_mode(avxpos4_g1_jac1 *, const avxpos4_g1_jac1 *, const uint8_t *, size_t, unsigned, unsigned);
int avxpos4_r52_g2_pmul1_mode(avxpos4_g2_jac1 *, const avxpos4_g2_jac1 *, const uint8_t *, size_t, unsigned, unsigned);
int avxpos4_r52_g1_pmul2_mode(avxpos4_g1_jac2 *, const avxpos4_g1_jac2 *, const uint8_t *const [2], size_t, unsigned, unsigned);
int avxpos4_r52_g2_pmul2_mode(avxpos4_g2_jac2 *, const avxpos4_g2_jac2 *, const uint8_t *const [2], size_t, unsigned, unsigned);
int avxpos4_r52_g1_pmul4_mode(avxpos4_g1_jac4 *, const avxpos4_g1_jac4 *, const uint8_t *const [4], size_t, unsigned, unsigned);
int avxpos4_r52_g2_pmul4_mode(avxpos4_g2_jac4 *, const avxpos4_g2_jac4 *, const uint8_t *const [4], size_t, unsigned, unsigned);
int avxpos4_r52_g1_pmul8_window(avxpos4_g1_jac8 *, const avxpos4_g1_jac8 *, const uint8_t *const [8], size_t, unsigned);
int avxpos4_r52_g2_pmul8_window(avxpos4_g2_jac8 *, const avxpos4_g2_jac8 *, const uint8_t *const [8], size_t, unsigned);
void avxpos4_pmul2_pack(uint64_t *, const void *, unsigned);
void avxpos4_pmul4_pack(uint64_t *, const void *, unsigned);
void avxpos4_pmul8_pack(uint64_t *, const void *, unsigned);
void avxpos4_pmul8_unpack(void *, const uint64_t *, unsigned);
int avxpos4_p1_affine_pmul1_mode(blst_p1 *, const blst_p1_affine *, const uint8_t *, size_t, unsigned, unsigned);
int avxpos4_p2_affine_pmul1_mode(blst_p2 *, const blst_p2_affine *, const uint8_t *, size_t, unsigned, unsigned);
int avxpos4_p1_affine_pmul2_mode(blst_p1 [2], const blst_p1_affine [2], const uint8_t *const [2], size_t, unsigned, unsigned);
int avxpos4_p2_affine_pmul2_mode(blst_p2 [2], const blst_p2_affine [2], const uint8_t *const [2], size_t, unsigned, unsigned);
int avxpos4_p1_affine_pmul4_mode(blst_p1 [4], const blst_p1_affine [4], const uint8_t *const [4], size_t, unsigned, unsigned);
int avxpos4_p2_affine_pmul4_mode(blst_p2 [4], const blst_p2_affine [4], const uint8_t *const [4], size_t, unsigned, unsigned);

static blst_p2_affine q[PB_MAX];
static blst_p1_affine p[PB_MAX];
static uint64_t sinkr(const r52_fp12 *x) { return x->c[0].c[0].v[0]; }

/* ---------------- Part M ---------------- */
enum { P_NARROW, P_W2, P_W4, P_W8, P_SCHED, P_COUNT };
static const char *pname[P_COUNT] = {"narrow", "w2", "w4", "w8", "sched"};

static int narrow_chunks(r52_fp12 *out, size_t n)
{
    r52_fp12 acc, part; size_t off = 0, take = n < 3 ? n : 3;
    if (r52_miller_narrow(&acc, q, p, take)) return -1;
    for (off = take; off < n; off += take) {
        take = n - off < 3 ? n - off : 3;
        if (r52_miller_narrow(&part, q + off, p + off, take)) return -1;
        { r52_fp12 tmp; r52_fp12_mul_layout(&tmp, &acc, &part); acc = tmp; }
    }
    *out = acc; return 0;
}
static int run_path(int path, r52_fp12 *out, size_t n)
{
    switch (path) {
    case P_NARROW: return narrow_chunks(out, n);
    case P_W2: return r52_miller_2(out, q, p, n);
    case P_W4: return r52_miller_4(out, q, p, n);
    case P_W8: return r52_miller_8(out, q, p, n);
    default: return r52_miller_scheduled(out, q, p, n);
    }
}
static int nmin = 1, nmax = 16;
static int valid(int path, int n) { return !((path == P_W2 || path == P_W4) && n > 16); }
static void check_miller(void)
{
    unsigned k = 0;
    for (int n = nmin; n <= nmax; n++) for (int path = 0; path < P_COUNT; path++) {
        if (!valid(path, n)) continue;
        r52_fp12 r; blst_fp12 x, g, want;
        T13_REQUIRE(!run_path(path, &r, (size_t)n));
        r52_fp12_export(&x, &r); blst_final_exp(&g, &x); pb_blst_gt(&want, q, p, n);
        if (!blst_fp12_is_equal(&g, &want)) { fprintf(stderr, "CHECK FAIL miller %s n=%d\n", pname[path], n); exit(1); }
        k++;
    }
    printf("CHECK PASS miller: %u path/n combinations equal blst\n", k);
}

/* ---------------- Part W ---------------- */
static blst_p1_affine g1a[8]; static blst_p2_affine g2a[8];
static uint8_t sc[8][8]; static const uint8_t *scp[8];
static avxpos4_g1_jac1 n1g1; static avxpos4_g2_jac1 n1g2;
static avxpos4_g1_jac2 n2g1; static avxpos4_g2_jac2 n2g2;
static avxpos4_g1_jac4 n4g1; static avxpos4_g2_jac4 n4g2;
static avxpos4_g1_jac8 n8g1; static avxpos4_g2_jac8 n8g2;

static void make_w_inputs(void)
{
    for (int i = 0; i < 8; i++) {
        unsigned char ikm[32]; blst_scalar sk; blst_p1 a; blst_p2 b;
        t13_seed_bytes(ikm, 0x5000 + (uint64_t)i); blst_keygen(&sk, ikm, 32, NULL, 0);
        blst_sk_to_pk_in_g1(&a, &sk); blst_sk_to_pk_in_g2(&b, &sk);
        blst_p1_to_affine(&g1a[i], &a); blst_p2_to_affine(&g2a[i], &b);
        t13_seed_bytes(ikm, 0x6000 + (uint64_t)i); memcpy(sc[i], ikm, 8); sc[i][7] |= 0x80; /* full 64-bit */
        scp[i] = sc[i];
    }
    blst_p1 j1; blst_p2 j2;
    blst_p1_from_affine(&j1, &g1a[0]); blst_p2_from_affine(&j2, &g2a[0]);
    T13_REQUIRE(!avxpos4_point1_from_mont384((uint64_t *)&n1g1, (const uint64_t *)&j1, avxpos4_point1_select(1, "jacobian", "add")));
    T13_REQUIRE(!avxpos4_point1_from_mont384((uint64_t *)&n1g2, (const uint64_t *)&j2, avxpos4_point1_select(2, "jacobian", "add")));
    avxpos4_pmul2_pack((uint64_t *)&n2g1, g1a, 1); avxpos4_pmul2_pack((uint64_t *)&n2g2, g2a, 2);
    avxpos4_pmul4_pack((uint64_t *)&n4g1, g1a, 1); avxpos4_pmul4_pack((uint64_t *)&n4g2, g2a, 2);
    avxpos4_pmul8_pack((uint64_t *)&n8g1, g1a, 1); avxpos4_pmul8_pack((uint64_t *)&n8g2, g2a, 2);
}
static void check_window(void)
{
    unsigned k = 0;
    for (unsigned w = 3; w <= 6; w++) {
        blst_p1 o1[8], e1; blst_p2 o2[8], e2; int width;
        for (width = 1; width <= 8; width *= 2) {
            if (width == 1) { T13_REQUIRE(!avxpos4_p1_affine_pmul1_mode(o1, g1a, sc[0], 64, w, 0));
                              T13_REQUIRE(!avxpos4_p2_affine_pmul1_mode(o2, g2a, sc[0], 64, w, 0)); }
            if (width == 2) { T13_REQUIRE(!avxpos4_p1_affine_pmul2_mode(o1, g1a, scp, 64, w, 0));
                              T13_REQUIRE(!avxpos4_p2_affine_pmul2_mode(o2, g2a, scp, 64, w, 0)); }
            if (width == 4) { T13_REQUIRE(!avxpos4_p1_affine_pmul4_mode(o1, g1a, scp, 64, w, 0));
                              T13_REQUIRE(!avxpos4_p2_affine_pmul4_mode(o2, g2a, scp, 64, w, 0)); }
            if (width == 8) { avxpos4_g1_jac8 t1; avxpos4_g2_jac8 t2;
                              T13_REQUIRE(!avxpos4_r52_g1_pmul8_window(&t1, &n8g1, scp, 64, w));
                              T13_REQUIRE(!avxpos4_r52_g2_pmul8_window(&t2, &n8g2, scp, 64, w));
                              avxpos4_pmul8_unpack(o1, (const uint64_t *)&t1, 1); avxpos4_pmul8_unpack(o2, (const uint64_t *)&t2, 2); }
            for (int l = 0; l < width; l++) {
                blst_p1 a; blst_p2 b; blst_p1_from_affine(&a, &g1a[l]); blst_p2_from_affine(&b, &g2a[l]);
                blst_p1_mult(&e1, &a, sc[l], 64); blst_p2_mult(&e2, &b, sc[l], 64);
                if (!blst_p1_is_equal(&o1[l], &e1) || !blst_p2_is_equal(&o2[l], &e2)) {
                    fprintf(stderr, "CHECK FAIL window w=%u width=%d lane=%d\n", w, width, l); exit(1); }
                k++;
            }
        }
    }
    printf("CHECK PASS window: %u lane results equal blst\n", k);
}
static void time_window(int round, int iter)
{
    double t;
    for (unsigned w = 3; w <= 6; w++) {
        avxpos4_g1_jac1 o11; avxpos4_g2_jac1 o12; avxpos4_g1_jac2 o21; avxpos4_g2_jac2 o22;
        avxpos4_g1_jac4 o41; avxpos4_g2_jac4 o42; avxpos4_g1_jac8 o81; avxpos4_g2_jac8 o82;
#define EMITW(width, grp) printf("W,%d,%s,%u,%d,%d,%.1f\n", width, grp, w, round, iter, t), fflush(stdout)
        T13_MEASURE(do { (void)avxpos4_r52_g1_pmul1_mode(&o11, &n1g1, sc[0], 64, w, 0); t13_sink ^= o11.xy[0]; } while (0), iter, t); EMITW(1, "G1");
        T13_MEASURE(do { (void)avxpos4_r52_g2_pmul1_mode(&o12, &n1g2, sc[0], 64, w, 0); t13_sink ^= o12.xy[0]; } while (0), iter, t); EMITW(1, "G2");
        T13_MEASURE(do { (void)avxpos4_r52_g1_pmul2_mode(&o21, &n2g1, scp, 64, w, 0); t13_sink ^= o21.xy[0]; } while (0), iter, t); EMITW(2, "G1");
        T13_MEASURE(do { (void)avxpos4_r52_g2_pmul2_mode(&o22, &n2g2, scp, 64, w, 0); t13_sink ^= o22.xy[0]; } while (0), iter, t); EMITW(2, "G2");
        T13_MEASURE(do { (void)avxpos4_r52_g1_pmul4_mode(&o41, &n4g1, scp, 64, w, 0); t13_sink ^= o41.x[0]; } while (0), iter, t); EMITW(4, "G1");
        T13_MEASURE(do { (void)avxpos4_r52_g2_pmul4_mode(&o42, &n4g2, scp, 64, w, 0); t13_sink ^= o42.x[0]; } while (0), iter, t); EMITW(4, "G2");
        T13_MEASURE(do { (void)avxpos4_r52_g1_pmul8_window(&o81, &n8g1, scp, 64, w); t13_sink ^= o81.x[0]; } while (0), iter, t); EMITW(8, "G1");
        T13_MEASURE(do { (void)avxpos4_r52_g2_pmul8_window(&o82, &n8g2, scp, 64, w); t13_sink ^= o82.x[0]; } while (0), iter, t); EMITW(8, "G2");
#undef EMITW
    }
}

int main(int argc, char **argv)
{
    t13_args a = t13_parse(argc, argv);
    const char *e; int do_w = !((e = getenv("SCHED_WINDOW")) && !strcmp(e, "0"));
    if ((e = getenv("SCHED_NMIN"))) nmin = atoi(e);
    if ((e = getenv("SCHED_NMAX"))) nmax = atoi(e);
    if (nmin < 1 || nmax > PB_MAX || nmin > nmax) { fprintf(stderr, "bad SCHED_NMIN/NMAX\n"); return 2; }
    pb_make_inputs(q, p); make_w_inputs();
    check_miller(); if (do_w) check_window();
    if (a.check) return 0;
    int miter = a.iter / 4 > 0 ? a.iter / 4 : 1;
    for (int round = 0; round < a.rounds; round++) {
        for (int n = nmin; n <= nmax; n++) for (int path = 0; path < P_COUNT; path++) {
            r52_fp12 r; double t;
            if (!valid(path, n)) continue;
            T13_MEASURE(do { (void)run_path(path, &r, (size_t)n); t13_sink ^= sinkr(&r); } while (0), miter, t);
            printf("M,%s,%d,%d,%d,%.1f\n", pname[path], n, round, miter, t); fflush(stdout);
        }
        if (do_w) time_window(round, a.iter);
    }
    printf("sink=%llu\n", (unsigned long long)t13_sink);
    return 0;
}
