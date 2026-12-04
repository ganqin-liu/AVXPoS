/* drand classic-chain (pedersen-bls-chained, min-pk, DST _NUL_) bulk verification harness.
 * Built twice: -DOPT (artifact libblst + opt libavxpos4_vms8.a) or plain (stock blst v0.3.16).
 * Methods:  single  = per-beacon verify (decode, G2 subgroup check, 2-pairing verify), as drand's sync manager does
 *           batch   = random 64-bit linear-combination batch, one Miller loop per beacon + one final exp
 *                     (blst: blst_pairing_chk_n_mul_n_aggr_pk_in_g1, dynamic per-item work split as in blst Go;
 *                      opt: avxpos4_vms8_accumulate with Prysm bridge.go static ranges, merge, finalverify)
 *           samekey = single-signer shortcut: e(pk, sum r_i H(m_i)) == e(g1, sum r_i sig_i): per-beacon decode,
 *                     subgroup check, hash-to-G2, then two 64-bit Pippenger MSMs (blst) and 2 Miller loops.
 *                     opt uses the opt 8/4/2/1-way decode, subgroup check and hash; MSM stays blst.
 * Messages are precomputed sha256(prev_sig || be64(round)) (SHA-256 of 104 bytes, < 1 us, excluded).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <pthread.h>
#include <time.h>
#include <sys/random.h>
#include <stdatomic.h>
#include "blst.h"
#ifdef OPT
#include "avxpos4_verify.h"
#include "avxpos4_vms8.h"
#include "avxpos4_frontend1.h"
#include "avxpos4_frontend2.h"
#include "avxpos4_frontend4.h"
#include "avxpos4_hash1.h"
#include "avxpos4_hash2.h"
#include "avxpos4_hash4.h"
#define BACKEND "opt"
#else
#define BACKEND "blst"
#endif

static const char DSTS[] = "BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_NUL_";
#define DSTL (sizeof(DSTS) - 1)
static const uint8_t *DST = (const uint8_t *)DSTS;
static size_t NB;
static uint8_t *SIG, *MSG;          /* NB*96, NB*32 */
static uint64_t *ROUND;
static blst_p1_affine PK, *PKS;    /* PKS: NB copies (VMS input layout) */

/* ---------------- persistent thread pool (main thread is worker 0) ---------------- */
typedef void (*task_fn)(int wid, void *arg);
static int POOL_T = 1;
static pthread_t TH[64];
static pthread_mutex_t MU = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t CV_START = PTHREAD_COND_INITIALIZER, CV_DONE = PTHREAD_COND_INITIALIZER;
static task_fn CUR_FN; static void *CUR_ARG; static int CUR_N; static unsigned GEN; static int PENDING; static int QUIT;
static void *pool_main(void *p) {
    int wid = (int)(intptr_t)p; unsigned my = 0;
    for (;;) {
        pthread_mutex_lock(&MU);
        while (GEN == my && !QUIT) pthread_cond_wait(&CV_START, &MU);
        if (QUIT) { pthread_mutex_unlock(&MU); return NULL; }
        my = GEN; task_fn fn = CUR_FN; void *arg = CUR_ARG; int n = CUR_N;
        pthread_mutex_unlock(&MU);
        if (wid < n) fn(wid, arg);
        pthread_mutex_lock(&MU);
        if (--PENDING == 0) pthread_cond_signal(&CV_DONE);
        pthread_mutex_unlock(&MU);
    }
}
static void pool_start(int t) {
    POOL_T = t; QUIT = 0;
    for (int i = 1; i < t; i++) pthread_create(&TH[i], NULL, pool_main, (void *)(intptr_t)i);
}
static void pool_stop(void) {
    pthread_mutex_lock(&MU); QUIT = 1; pthread_cond_broadcast(&CV_START); pthread_mutex_unlock(&MU);
    for (int i = 1; i < POOL_T; i++) pthread_join(TH[i], NULL);
    POOL_T = 1; GEN = 0;
}
static void pool_run(int n, task_fn fn, void *arg) {
    if (n <= 1 || POOL_T == 1) { for (int i = 0; i < n; i++) fn(i, arg); return; }
    pthread_mutex_lock(&MU);
    CUR_FN = fn; CUR_ARG = arg; CUR_N = n; PENDING = POOL_T - 1; GEN++;
    pthread_cond_broadcast(&CV_START);
    pthread_mutex_unlock(&MU);
    fn(0, arg);
    pthread_mutex_lock(&MU);
    while (PENDING) pthread_cond_wait(&CV_DONE, &MU);
    pthread_mutex_unlock(&MU);
}

/* Prysm bridge.go splitMAVBatchRanges / mavWorkerItemsCeil */
static size_t items_ceil(size_t t) {
    if (t <= 1) return 1;
    if (t <= 2) return 2;
    if (t <= 4) return 4;
    if (t <= 8) return 8;
    if (t <= 12) return 12;
    if (t <= 16) return 16;
    if (t <= 24) return 24;
    return (t + 7) / 8 * 8;
}
typedef struct { size_t s, e; } range;
static int split_ranges(size_t n, int T, range *r) {
    size_t w = (size_t)T < n ? (size_t)T : n; if (!w) w = 1;
    size_t size = items_ceil((n + w - 1) / w); int k = 0;
    for (size_t s = 0; s < n; s += size) { r[k].s = s; r[k].e = s + size < n ? s + size : n; k++; }
    return k;
}
static void static_ranges(size_t n, int T, range *r) {   /* even contiguous split for single/samekey */
    for (int w = 0; w < T; w++) { r[w].s = n * w / T; r[w].e = n * (w + 1) / T; }
}

/* ---------------- job description ---------------- */
typedef struct {
    const uint8_t *sig, *msg, *scal; size_t n; int T;
    range r[64]; int nr;
    atomic_size_t next; atomic_int fail;
    blst_pairing *ctx[64];
    blst_p2 accS[64], accH[64]; int accset[64];
} job;
static blst_pairing *CTXMEM[64];

/* ---- single ---- */
static int verify_one(const uint8_t *sig96, const uint8_t *msg32) {
    blst_p2_affine s;
    if (blst_p2_uncompress(&s, sig96) != BLST_SUCCESS) return 0;
#ifdef OPT
    if (!(blst_p2_affine_is_inf(&s) || avxpos4_p2_affine_groupcheck1(&s))) return 0;
    return avxpos4_single_verify_pk_in_g1(&PK, &s, msg32, 32, DST, DSTL, NULL, 0) == BLST_SUCCESS;
#else
    if (!blst_p2_affine_in_g2(&s)) return 0;
    return blst_core_verify_pk_in_g1(&PK, &s, true, msg32, 32, DST, DSTL, NULL, 0) == BLST_SUCCESS;
#endif
}
static void single_task(int w, void *a) {
    job *j = a;
    for (size_t i = j->r[w].s; i < j->r[w].e; i++) {
        if (atomic_load_explicit(&j->fail, memory_order_relaxed)) return;
        if (!verify_one(j->sig + 96 * i, j->msg + 32 * i)) { atomic_store(&j->fail, 1); return; }
    }
}

/* ---- batch ---- */
#ifdef OPT
static void batch_task(int w, void *a) {
    job *j = a; blst_pairing *ctx = j->ctx[w]; size_t s = j->r[w].s, n = j->r[w].e - s;
    if (avxpos4_vms8_accumulate(ctx, PKS + s, 0, j->sig + 96 * s, 1, j->msg + 32 * s, j->scal + 8 * s, n) != BLST_SUCCESS)
        atomic_store(&j->fail, 1);
    avxpos4_vms8_commit(ctx);
}
#else
static void batch_task(int w, void *a) {   /* blst Go MultipleAggregateVerify shape: atomic per-item counter */
    job *j = a; blst_pairing *ctx = j->ctx[w];
    for (;;) {
        size_t i = atomic_fetch_add_explicit(&j->next, 1, memory_order_relaxed);
        if (i >= j->n || atomic_load_explicit(&j->fail, memory_order_relaxed)) break;
        blst_p2_affine s;
        if (blst_p2_uncompress(&s, j->sig + 96 * i) != BLST_SUCCESS || !blst_p2_affine_in_g2(&s)) { atomic_store(&j->fail, 1); break; }
        if (blst_pairing_chk_n_mul_n_aggr_pk_in_g1(ctx, &PK, false, &s, false, j->scal + 8 * i, 64, j->msg + 32 * i, 32, NULL, 0) != BLST_SUCCESS) {
            atomic_store(&j->fail, 1); break;
        }
    }
    blst_pairing_commit(ctx);
}
#endif

/* ---- samekey ---- */
#ifdef OPT
static int decode_chunk(blst_p2_affine *out, const uint8_t *in, size_t k) {
    if (k >= 5) return avxpos4_p2s_uncompress_batch8_v8x(out, in, k) != 0;
    if (k >= 3) return avxpos4_p2s_uncompress_batch4_v4x(out, in, k) != 0;
    if (k == 2) return avxpos4_p2s_uncompress_batch2_v2x(out, in, k) != 0;
    return blst_p2_uncompress(out, in) == BLST_SUCCESS;
}
static int group_chunk(const blst_p2_affine *in, size_t k) {
    if (k >= 5) return avxpos4_p2_affines_groupcheck_batch8(in, k) != 0;
    if (k >= 3) return avxpos4_p2_affines_groupcheck_batch4(in, k) != 0;
    if (k == 2) return avxpos4_p2_affines_groupcheck_batch2(in, k) != 0;
    return avxpos4_p2_affine_groupcheck1(in) != 0;
}
static void hash_chunk(blst_p2 *out, const uint8_t *msg, size_t k) {
    const unsigned char *m[8]; size_t ml[8]; blst_p2 tmp[8];
    for (size_t i = 0; i < 8; i++) { m[i] = msg + 32 * (i < k ? i : k - 1); ml[i] = 32; }
    if (k >= 5) { avxpos4_hash_to_g2_8x(tmp, m, ml, DST, DSTL, NULL, NULL); }
    else if (k >= 3) { avxpos4_hash_to_g2_4x(tmp, m, ml, DST, DSTL, NULL, NULL); }
    else if (k == 2) { avxpos4_hash_to_g2_2x(tmp, m, ml, DST, DSTL, NULL, NULL); }
    else { avxpos4_hash_to_g2_1x(tmp, m[0], 32, DST, DSTL, NULL, 0); }
    memcpy(out, tmp, k * sizeof(blst_p2));
}
#endif
static void samekey_task(int w, void *a) {
    job *j = a; size_t s = j->r[w].s, n = j->r[w].e - s;
    j->accset[w] = 0;
    if (!n) return;
    blst_p2_affine *SA = malloc(n * sizeof *SA), *HA = malloc(n * sizeof *HA);
    blst_p2 *H = malloc(n * sizeof *H);
    const blst_p2_affine **pS = malloc(n * sizeof *pS), **pH = malloc(n * sizeof *pH);
    const blst_p2 **pJ = malloc(n * sizeof *pJ); const uint8_t **pk = malloc(n * sizeof *pk);
    int ok = 1;
#ifdef OPT
    for (size_t c = 0; c < n && ok; c += 8) {
        size_t k = n - c < 8 ? n - c : 8;
        if (!decode_chunk(SA + c, j->sig + 96 * (s + c), k) || !group_chunk(SA + c, k)) { ok = 0; break; }
        hash_chunk(H + c, j->msg + 32 * (s + c), k);
    }
#else
    for (size_t i = 0; i < n; i++) {
        if (blst_p2_uncompress(&SA[i], j->sig + 96 * (s + i)) != BLST_SUCCESS || !blst_p2_affine_in_g2(&SA[i])) { ok = 0; break; }
        blst_hash_to_g2(&H[i], j->msg + 32 * (s + i), 32, DST, DSTL, NULL, 0);
    }
#endif
    if (ok) {
        for (size_t i = 0; i < n; i++) { pS[i] = &SA[i]; pH[i] = &HA[i]; pJ[i] = &H[i]; pk[i] = j->scal + 8 * (s + i); }
        blst_p2s_to_affine(HA, pJ, n);
        limb_t *scratch = malloc(blst_p2s_mult_pippenger_scratch_sizeof(n) + 64);
        blst_p2s_mult_pippenger(&j->accS[w], pS, n, pk, 64, scratch);
        blst_p2s_mult_pippenger(&j->accH[w], pH, n, pk, 64, scratch);
        free(scratch);
        j->accset[w] = 1;
    } else atomic_store(&j->fail, 1);
    free(SA); free(HA); free(H); free(pS); free(pH); free(pJ); free(pk);
}

enum { M_SINGLE, M_BATCH, M_SAMEKEY };
static const char *MNAME[] = { "single", "batch", "samekey" };

static void rand_scalars(uint8_t *sc, size_t n) {
    size_t got = 0; while (got < 8 * n) { ssize_t r = getrandom(sc + got, 8 * n - got, 0); if (r > 0) got += (size_t)r; }
    for (size_t i = 0; i < n; i++) { int z = 1; for (int b = 0; b < 8; b++) if (sc[8 * i + b]) z = 0; if (z) sc[8 * i] = 1; }
}

static int verify_set(int method, const uint8_t *sig, const uint8_t *msg, size_t n, int T, uint8_t *scal) {
    job j; memset(&j, 0, sizeof j);
    j.sig = sig; j.msg = msg; j.n = n; j.T = T; atomic_init(&j.next, 0); atomic_init(&j.fail, 0);
    if (method == M_SINGLE) {
        int w = (size_t)T < n ? T : (int)n; static_ranges(n, w, j.r);
        pool_run(w, single_task, &j);
        return !atomic_load(&j.fail);
    }
    rand_scalars(scal, n); j.scal = scal;
    if (method == M_BATCH) {
#ifdef OPT
        int w = split_ranges(n, T, j.r);
#else
        int w = (size_t)T < n ? T : (int)n;
#endif
        for (int i = 0; i < w; i++) { j.ctx[i] = CTXMEM[i]; blst_pairing_init(j.ctx[i], true, DST, DSTL); }
        pool_run(w, batch_task, &j);
        if (atomic_load(&j.fail)) return 0;
        for (int i = 1; i < w; i++) if (blst_pairing_merge(j.ctx[0], j.ctx[i]) != BLST_SUCCESS) return 0;
#ifdef OPT
        avxpos4_vms8_commit(j.ctx[0]);
        return avxpos4_vms8_finalverify(j.ctx[0]);
#else
        return blst_pairing_finalverify(j.ctx[0], NULL);
#endif
    }
    /* samekey */
    int w = (size_t)T < n ? T : (int)n; static_ranges(n, w, j.r);
    pool_run(w, samekey_task, &j);
    if (atomic_load(&j.fail)) return 0;
    /* combine per-worker partial sums (blst_p2s_add over affine partials; the artifact blst.h changed
       blst_p2_add_or_double's signature, so avoid it) */
    blst_p2_affine pa[64], ph[64]; const blst_p2_affine *ppa[64], *pph[64]; int k = 0;
    for (int i = 0; i < w; i++) if (j.accset[i]) { blst_p2_to_affine(&pa[k], &j.accS[i]); blst_p2_to_affine(&ph[k], &j.accH[i]); ppa[k] = &pa[k]; pph[k] = &ph[k]; k++; }
    blst_p2 S, Hs;
    blst_p2s_add(&S, ppa, k); blst_p2s_add(&Hs, pph, k);
    blst_p2_affine Sa, Ha; blst_p2_to_affine(&Sa, &S); blst_p2_to_affine(&Ha, &Hs);
    if (blst_p2_is_inf(&S) || blst_p2_is_inf(&Hs)) return blst_p2_is_inf(&S) && blst_p2_is_inf(&Hs);
    blst_fp12 a, b;
    blst_miller_loop(&a, &Ha, &PK);
    blst_miller_loop(&b, &Sa, blst_p1_affine_generator());
    return blst_fp12_finalverify(&a, &b);
}

/* ---------------- data ---------------- */
static int hexv(int c) { return c <= '9' ? c - '0' : (c | 32) - 'a' + 10; }
static void load(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    char magic[4]; uint64_t n; uint8_t pk48[48];
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "DRND", 4) || fread(&n, 8, 1, f) != 1 || fread(pk48, 1, 48, f) != 48) { fprintf(stderr, "bad file\n"); exit(1); }
    NB = n; SIG = malloc(96 * n); MSG = malloc(32 * n); ROUND = malloc(8 * n); PKS = malloc(n * sizeof *PKS);
    for (size_t i = 0; i < n; i++)
        if (fread(&ROUND[i], 8, 1, f) != 1 || fread(SIG + 96 * i, 1, 96, f) != 96 || fread(MSG + 32 * i, 1, 32, f) != 32) { fprintf(stderr, "short file\n"); exit(1); }
    fclose(f);
    if (blst_p1_uncompress(&PK, pk48) != BLST_SUCCESS || !blst_p1_affine_in_g1(&PK) || blst_p1_affine_is_inf(&PK)) { fprintf(stderr, "bad pk\n"); exit(1); }
    for (size_t i = 0; i < n; i++) PKS[i] = PK;
    (void)hexv;
}

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static int cmpd(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }

/* ---------------- correctness ---------------- */
static void random_nonsubgroup(uint8_t out[96]) {   /* on-curve E2 point outside G2, compressed */
    for (;;) {
        uint8_t e[96]; blst_p2_affine p; if (getrandom(e, 96, 0) != 96) continue;
        e[0] = (e[0] & 0x1f) | 0x80; e[0] &= 0x9f; e[48] &= 0x0f;   /* compressed flag, small coords (< p) */
        e[0] = (e[0] & 0x8f);
        if (blst_p2_uncompress(&p, e) == BLST_SUCCESS && !blst_p2_affine_is_inf(&p) && !blst_p2_affine_in_g2(&p)) { memcpy(out, e, 96); return; }
    }
}
static int check(void) {
    long bad = 0, cases = 0;
    /* 1. ground truth: every beacon verifies individually (stock path) */
    pool_start(1);
    size_t okc = 0; for (size_t i = 0; i < NB; i++) okc += verify_one(SIG + 96 * i, MSG + 32 * i);
    printf("[%s] individual verify of %zu real beacons: %zu valid\n", BACKEND, NB, okc);
    if (okc != NB) { printf("FAIL: DST/message format mismatch\n"); return 1; }
    pool_stop();
    size_t sizes[] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,24,25,31,32,33,63,64,65,100,127,128,129,255,256,1000,2880,4096};
    uint8_t *sg = malloc(96 * NB), *ms = malloc(32 * NB), *sc = malloc(8 * NB), nsg[96]; random_nonsubgroup(nsg);
    uint8_t infsig[96] = {0xc0};
    for (int T = 1; T <= 4; T++) {
        pool_start(T);
        for (size_t zi = 0; zi < sizeof sizes / sizeof *sizes; zi++) {
            size_t n = sizes[zi]; if (n > NB) continue;
            size_t off = (zi * 131) % (NB - n + 1);
            size_t pos[3] = {0, n / 2, n - 1};
            for (int m = 0; m < 3; m++) {
                for (int mut = 0; mut <= 6; mut++) {
                    int big = n > 256;   /* large batches: valid + mutations 1/3/6 at the middle position only */
                    if (big && !(mut == 0 || mut == 1 || mut == 3 || mut == 6)) continue;
                    for (int pi = (big && mut ? 1 : 0); pi < (mut ? (big ? 2 : 3) : 1); pi++) {
                        if (mut == 3 && n < 2) continue;
                        memcpy(sg, SIG + 96 * off, 96 * n); memcpy(ms, MSG + 32 * off, 32 * n);
                        size_t p = pos[pi], q = (p + 1) % n;
                        switch (mut) {
                        case 1: memcpy(sg + 96 * p, SIG + 96 * ((off + p + 1) % NB), 96); break; /* sig of another round */
                        case 2: ms[32 * p + 5] ^= 0x40; break;                                   /* altered message */
                        case 3: { uint8_t t[96]; memcpy(t, sg + 96 * p, 96); memcpy(sg + 96 * p, sg + 96 * q, 96); memcpy(sg + 96 * q, t, 96); } break; /* swapped sigs */
                        case 4: memcpy(sg + 96 * p, infsig, 96); break;                          /* infinity signature */
                        case 5: sg[96 * p] = 0x1f; break;                                        /* bad encoding (no compression flag) */
                        case 6: memcpy(sg + 96 * p, nsg, 96); break;                             /* on curve, not in G2 */
                        }
                        int truth = (mut == 0);
                        int got = verify_set(m, sg, ms, n, T, sc);
                        cases++;
                        if (got != truth) { bad++; printf("DISAGREE T=%d n=%zu method=%s mut=%d pos=%zu got=%d truth=%d\n", T, n, MNAME[m], mut, p, got, truth); }
                    }
                }
            }
        }
        pool_stop();
    }
    printf("[%s] %ld batch cases (3 methods x 34 sizes x threads 1-4; n<=256: valid + 6 mutations x 3 positions; n>256: valid + 3 mutations at the middle), %ld disagreements with ground truth\n", BACKEND, cases, bad);
    return bad != 0;
}

/* ---------------- benchmark ---------------- */
static void bench(int method, int T, size_t n, double min_s, int min_reps) {
    static double t[100000]; int reps = 0; double total = 0; uint8_t *sc = malloc(8 * NB);
    pool_start(T);
    verify_set(method, SIG, MSG, n, T, sc); /* warm-up */
    while ((total < min_s || reps < min_reps) && reps < 100000) {
        size_t off = ((size_t)reps * 977) % (NB - n + 1);
        double a = now(); int ok = verify_set(method, SIG + 96 * off, MSG + 32 * off, n, T, sc); double b = now();
        if (!ok) { fprintf(stderr, "unexpected reject\n"); exit(2); }
        t[reps++] = b - a; total += b - a;
    }
    pool_stop();
    qsort(t, reps, sizeof *t, cmpd);
    double med = t[reps / 2], mean = total / reps;
    printf("%s,%s,%d,%zu,%d,%.4f,%.4f,%.4f,%.2f\n", BACKEND, MNAME[method], T, n, reps, med * 1e3, mean * 1e3, t[0] * 1e3, med * 1e6 / n);
    fflush(stdout); free(sc);
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s data.bin check | bench METHODS THREADS SIZES [min_s] [min_reps]\n", argv[0]); return 1; }
    load(argv[1]);
    for (int i = 0; i < 64; i++) CTXMEM[i] = aligned_alloc(64, (blst_pairing_sizeof() + 63) / 64 * 64);
    if (!strcmp(argv[2], "check")) return check();
    double min_s = argc > 6 ? atof(argv[6]) : 2.0; int min_reps = argc > 7 ? atoi(argv[7]) : 5;
    printf("backend,method,threads,n,reps,median_ms,mean_ms,min_ms,us_per_beacon\n");
    char *ms = strdup(argv[3]);
    for (char *m = strtok(ms, ","); m; m = strtok(NULL, ",")) {
        int method = !strcmp(m, "single") ? M_SINGLE : !strcmp(m, "batch") ? M_BATCH : M_SAMEKEY;
        char *ts = strdup(argv[4]), *sv1;
        for (char *tt = strtok_r(ts, ",", &sv1); tt; tt = strtok_r(NULL, ",", &sv1)) {
            char *ss = strdup(argv[5]), *sv2;
            for (char *s = strtok_r(ss, ",", &sv2); s; s = strtok_r(NULL, ",", &sv2)) {
                size_t n = strtoul(s, NULL, 10); if (n > NB) continue;
                bench(method, atoi(tt), n, min_s, min_reps);
            }
            free(ss);
        }
        free(ts);
    }
    return 0;
}
