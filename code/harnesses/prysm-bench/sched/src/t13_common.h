/* Table 13 (low-level operations) harness for the R52 backend.
 * Timing, warm-up and inputs replicate base-backend/test_lowlevel_bench.c:
 * cpuid-serialized RDTSC around ITER back-to-back calls, warm-up
 * max(200, ITER/10) calls, the same seeded blst-generated inputs.
 * Output: one CSV line per measurement,
 *   T13,<row>,<n>,r52,<round>,<iters>,<tsc_per_call>
 * where one call processes n instances (cycles per instance = value / n). */
#ifndef T13_COMMON_H
#define T13_COMMON_H
#include <blst.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static volatile uint64_t t13_sink;

static inline uint64_t t13_tsc(void)
{
    /* Same sequence as base-backend/src/rdtsc64.S: cpuid; rdtsc; cpuid. */
    uint32_t lo, hi, a, b, c, d;
    __asm__ volatile("xor %%eax,%%eax\n\tcpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) :: "memory");
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi) :: "memory");
    __asm__ volatile("xor %%eax,%%eax\n\tcpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) :: "memory");
    (void)a; (void)b; (void)c; (void)d;
    return ((uint64_t)hi << 32) | lo;
}

static inline int t13_warm(int iter) { return iter < 200 ? 200 : iter / 10; }

/* Run X warm times, then time ITER back-to-back runs. OUT: TSC per call. */
#define T13_MEASURE(X, ITER, OUT)                         \
    do {                                                  \
        int _w = t13_warm(ITER);                          \
        for (int _i = 0; _i < _w; _i++) { X; }            \
        uint64_t _s = t13_tsc();                          \
        for (int _i = 0; _i < (ITER); _i++) { X; }        \
        uint64_t _e = t13_tsc();                          \
        (OUT) = (double)(_e - _s) / (double)(ITER);       \
    } while (0)

typedef struct { int check, iter, line_iter, rounds; } t13_args;

static inline t13_args t13_parse(int argc, char **argv)
{
    t13_args a = { 0, 200000, 100000, 1 };
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--check")) a.check = 1;
        else if (!strcmp(argv[i], "--iter") && i + 1 < argc) a.iter = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--line-iter") && i + 1 < argc) a.line_iter = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--rounds") && i + 1 < argc) a.rounds = atoi(argv[++i]);
        else { fprintf(stderr, "usage: %s [--check] [--iter N] [--line-iter N] [--rounds R]\n", argv[0]); exit(2); }
    }
    if (a.iter <= 0 || a.line_iter <= 0 || a.rounds <= 0) { fprintf(stderr, "bad arguments\n"); exit(2); }
    return a;
}

static inline void t13_emit(const char *row, int n, int round, int iter, double tsc)
{ printf("T13,%s,%d,r52,%d,%d,%.3f\n", row, n, round, iter, tsc); fflush(stdout); }

#define T13_REQUIRE(x) do { if (!(x)) { fprintf(stderr, "CHECK FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

/* ---- Inputs: identical generators to test_lowlevel_bench.c ---- */
static void t13_seed_bytes(unsigned char out[32], uint64_t seed)
{
    uint64_t x = seed ^ 0x9e3779b97f4a7c15ULL;
    for (int i = 0; i < 32; i++) {
        x = x * 6364136223846793005ULL + 1442695040888963407ULL + (uint64_t)i;
        out[i] = (unsigned char)(x >> 56);
    }
}
static void t13_make_g1_points(blst_p1 *out, int n, uint64_t seed0)
{
    for (int i = 0; i < n; i++) {
        blst_scalar sk; unsigned char ikm[32];
        t13_seed_bytes(ikm, seed0 + (uint64_t)i);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g1(&out[i], &sk);
    }
}
static void t13_make_g2_points(blst_p2 *out, int n, uint64_t seed0)
{
    for (int i = 0; i < n; i++) {
        blst_scalar sk; unsigned char ikm[32];
        t13_seed_bytes(ikm, seed0 + (uint64_t)i);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&out[i], &sk);
    }
}
static void t13_make_fp_inputs(blst_fp *out, int n)
{
    blst_p1 p[8];
    t13_make_g1_points(p, n, 0x6600u);
    for (int i = 0; i < n; i++) memcpy(out[i].l, p[i].x.l, sizeof(out[i].l));
}
/* Same Fp12/line inputs as make_fp12_inputs(): coefficients from G2 x,y,z. */
static void t13_make_fp12_inputs(blst_fp12 *a, blst_fp6 *line, int n)
{
    blst_p2 p[8];
    t13_make_g2_points(p, n, 0x5500u);
    memset(a, 0, (size_t)n * sizeof(*a));
    memset(line, 0, (size_t)n * sizeof(*line));
    for (int i = 0; i < n; i++) {
        a[i].fp6[0].fp2[0] = p[i].x; a[i].fp6[0].fp2[1] = p[i].y; a[i].fp6[0].fp2[2] = p[i].z;
        a[i].fp6[1] = a[i].fp6[0];
        line[i].fp2[0] = p[i].x; line[i].fp2[1] = p[i].y; line[i].fp2[2] = p[i].z;
    }
}
#endif
