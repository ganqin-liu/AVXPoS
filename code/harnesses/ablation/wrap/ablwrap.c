/*
 * ablwrap.c -- link-time kernel substitution and stage timers for the AVXPoS
 * same-adapter ablation (earlier, Intel i3-1005G1).  See ../B-Q3_C-Q3_ablation/README.md.
 *
 * NOTHING under $FIELD_IMPL or avxpos-artifact is edited.
 * This object is linked (via go test -ldflags "-extldflags=...") into a Prysm
 * crypto/bls/blst test ELF built from the unmodified avxpos4 integration tree
 * and the verified native archive, with GNU ld symbol wrapping:
 *
 *   -Wl,--wrap=avxpos4_vms8_accumulate -Wl,--wrap=avxpos4_vms8_commit
 *   -Wl,--wrap=avxpos4_vms8_finalverify
 *   (+ every symbol in stage_symbols.txt when compiled with ABL_STAGE_TIMING=1)
 *
 * Every call crossing an object-file boundary to a wrapped symbol X lands in
 * __wrap_X; __real_X is the original definition.  The three avxpos4_vms8_*
 * entry points are the only native calls of the opt VMS range kernel
 * (bridge4.c: opt_accumulate / opt_commit / opt_finalverify), so the Go
 * adapter (contiguous buffers, scalar generation, range planning, worker
 * goroutines, BLST context allocation and merge) is byte-for-byte the
 * production one in every mode.
 *
 * Runtime selection, read once from the environment at the first call:
 *   ABL_VMS_KERNEL = native | width1 | blst        (default: native)
 *     native  pass-through: production opt width-adaptive 8/4/2/1 route (arm 3)
 *     width1  each Go-formed range is fed to the production route one item at
 *             a time on the same context: frontends at width one, the narrow
 *             single-instance Miller loop per item, one GT product per item
 *             (arm 2p: no cross-instance SIMD, single-instance SIMD kernels)
 *     blst    each range is processed by plain BLST per item
 *             (blst_p2_uncompress + blst_pairing_chk_n_mul_n_aggr_pk_in_g1,
 *             i.e. what Prysm/blst does per item), committed and
 *             final-verified by BLST (arm 4: same adapter, no SIMD at all)
 *   ABL_STAGE_OUT   append stage snapshots to this file (timing build only;
 *                   default: stderr)
 *   ABL_STAGE_EVERY snapshot after every N top-level verifications (default 16)
 *
 * The avx backend never calls avxpos4_vms8_*; this object does not
 * change it.  The ablation ELF must only be used for VMS measurements.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <stdarg.h>
#include <fcntl.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <x86intrin.h>

#include "blst.h"
#include "avxpos4_vms8.h"
#include "avxpos4_pairing.h"
#include "avxpos4_frontend2.h"
#include "avxpos4_frontend4.h"
#include "avxpos4_hash1.h"
#include "avxpos4_hash2.h"
#include "avxpos4_hash4.h"
#include "avxpos4_pmul2.h"
#include "avxpos4_pmul4.h"
#include "avxpos4_sum8.h"
#include "frontend1_compat.h"

#ifndef ABL_STAGE_TIMING
#define ABL_STAGE_TIMING 0
#endif

enum { MODE_NATIVE = 0, MODE_WIDTH1 = 1, MODE_BLST = 2 };
static const char *const mode_name[] = {"native", "width1", "blst"};
static int abl_mode = MODE_NATIVE;
static pthread_once_t abl_once = PTHREAD_ONCE_INIT;

#if ABL_STAGE_TIMING
static int out_fd = 2;
static uint64_t snap_every = 16;
#endif

static void abl_init(void)
{
    const char *m = getenv("ABL_VMS_KERNEL");
    if (!m || !*m || !strcmp(m, "native")) abl_mode = MODE_NATIVE;
    else if (!strcmp(m, "width1")) abl_mode = MODE_WIDTH1;
    else if (!strcmp(m, "blst")) abl_mode = MODE_BLST;
    else {
        fprintf(stderr, "ABLWRAP FATAL unknown ABL_VMS_KERNEL=%s\n", m);
        abort();
    }
#if ABL_STAGE_TIMING
    const char *o = getenv("ABL_STAGE_OUT");
    if (o && *o) {
        out_fd = open(o, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
        if (out_fd < 0) {
            fprintf(stderr, "ABLWRAP FATAL open %s: %s\n", o, strerror(errno));
            abort();
        }
    }
    const char *e = getenv("ABL_STAGE_EVERY");
    if (e && *e) {
        unsigned long long v = strtoull(e, NULL, 10);
        if (v > 0) snap_every = v;
    }
#endif
    fprintf(stderr, "ABLWRAP pid=%d mode=%s timing=%d\n", (int)getpid(),
            mode_name[abl_mode], ABL_STAGE_TIMING);
    fflush(stderr);
}
static inline void abl_ensure(void) { pthread_once(&abl_once, abl_init); }

/* ------------------------------------------------------------------ */
/* Stage timing (only in the ABL_STAGE_TIMING build).                   */
/* ------------------------------------------------------------------ */
#if ABL_STAGE_TIMING
enum { CTX_NONE, CTX_ACC, CTX_FIN, CTX_COMMIT, NCTX };
static const char *const ctx_name[NCTX] = {"none", "acc", "fin", "commit"};

#define STAGE_LIST(X)                                   \
    X(avxpos4_p2s_uncompress_batch8_v8x)                \
    X(avxpos4_p2s_uncompress_batch4_v4x)                \
    X(avxpos4_p2s_uncompress_batch2_v2x)                \
    X(blst_p2_uncompress)                               \
    X(avxpos4_p2_affines_groupcheck_batch8)             \
    X(avxpos4_p2_affines_groupcheck_batch4)             \
    X(avxpos4_p2_affines_groupcheck_batch2)             \
    X(avxpos4_p2_affine_groupcheck1_compat)             \
    X(avxpos4_p1_affines_groupcheck_batch8)             \
    X(avxpos4_p1_affines_groupcheck_batch4)             \
    X(avxpos4_p1_affines_groupcheck_batch2)             \
    X(avxpos4_p1_affine_groupcheck1_compat)             \
    X(avxpos4_hash_to_g2_8x)                            \
    X(avxpos4_hash_to_g2_4x)                            \
    X(avxpos4_hash_to_g2_2x)                            \
    X(avxpos4_hash_to_g2_1x)                            \
    X(blst_p2s_to_affine)                               \
    X(blst_p2_to_affine)                                \
    X(avxpos4_p2_affine_pmul_sum8)                      \
    X(avxpos4_p2_affine_pmul_sum4)                      \
    X(avxpos4_p2_affine_pmul_sum2)                      \
    X(avxpos4_p2_affine_pmul1_compat)                   \
    X(avxpos4_p2_affine_pmul8)                          \
    X(avxpos4_p1_affine_pmul8)                          \
    X(avxpos4_p1_affine_pmul4)                          \
    X(avxpos4_p1_affine_pmul2)                          \
    X(avxpos4_p1_affine_pmul1_compat)                   \
    X(blst_p1s_to_affine)                               \
    X(blst_p1_to_affine)                                \
    X(avxpos4_miller_loop_n)                            \
    X(avxpos4_miller_loop_1)                            \
    X(avxpos4_fp12_mul)                                 \
    X(avxpos4_fp12_finalverify)                         \
    X(blst_pairing_init)                                \
    X(blst_pairing_merge)                               \
    X(blst_pairing_chk_n_mul_n_aggr_pk_in_g1)           \
    X(blst_pairing_commit)                              \
    X(blst_pairing_finalverify)

#define ENUM_ID(name) S_##name,
enum { STAGE_LIST(ENUM_ID) NSTAGE };
#define NAME_STR(name) #name,
static const char *const stage_name[NSTAGE] = {STAGE_LIST(NAME_STR)};

typedef struct { uint64_t calls, ticks; } ctr_t;
static ctr_t top_ctr[NSTAGE][NCTX];  /* outermost stage call, by caller context */
static ctr_t nested_ctr[NSTAGE];     /* called from inside another stage        */
static ctr_t acc_ctr, commit_ctr, fin_ctr;
static uint64_t acc_items, top_verify, blst_top_verify;
/* Per-call wall phases of one opt VMS call (calls are sequential). */
static uint64_t ph_first_init = UINT64_MAX, ph_acc_first = UINT64_MAX, ph_acc_last;
static uint64_t ph_calls, ph_ticks[4];
static __thread int tl_depth, tl_ctx;
static pthread_mutex_t snap_lock = PTHREAD_MUTEX_INITIALIZER;
static int header_done;

static inline uint64_t rd(void) { return __rdtsc(); }
static inline void add(ctr_t *c, uint64_t dt)
{
    __atomic_fetch_add(&c->calls, 1, __ATOMIC_RELAXED);
    __atomic_fetch_add(&c->ticks, dt, __ATOMIC_RELAXED);
}
static inline uint64_t ld(const uint64_t *p) { return __atomic_load_n(p, __ATOMIC_RELAXED); }
static inline void amin(uint64_t *p, uint64_t v)
{
    uint64_t cur = ld(p);
    while (v < cur && !__atomic_compare_exchange_n(p, &cur, v, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
}
static inline void amax(uint64_t *p, uint64_t v)
{
    uint64_t cur = ld(p);
    while (v > cur && !__atomic_compare_exchange_n(p, &cur, v, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
}
static inline int stage_enter(uint64_t *t0) { int top = tl_depth++ == 0; *t0 = rd(); return top; }
static inline void stage_leave(int id, int top, uint64_t t0)
{
    uint64_t dt = rd() - t0;
    tl_depth--;
    if (top) add(&top_ctr[id][tl_ctx], dt);
    else add(&nested_ctr[id], dt);
}

static void put(char *buf, size_t cap, size_t *len, const char *fmt, ...)
    __attribute__((format(printf, 4, 5)));
static void put(char *buf, size_t cap, size_t *len, const char *fmt, ...)
{
    va_list ap;
    if (*len >= cap) return;
    va_start(ap, fmt);
    int w = vsnprintf(buf + *len, cap - *len, fmt, ap);
    va_end(ap);
    if (w > 0) *len += (size_t)w;
}
static void write_all(const char *buf, size_t len)
{
    while (len) {
        ssize_t w = write(out_fd, buf, len);
        if (w <= 0) { if (w < 0 && errno == EINTR) continue; return; }
        buf += w; len -= (size_t)w;
    }
}
static void snapshot(uint64_t verifies)
{
    static char buf[1 << 16];
    struct timespec ts;
    size_t len = 0;
    pthread_mutex_lock(&snap_lock);
    if (!header_done) {
        put(buf, sizeof buf, &len, "ABLHDR,mode,verifies,blst_verifies,tsc,mono_ns,"
            "ph_calls,ph0_init_to_acc,ph1_acc_span,ph2_acc_to_fin,ph3_fin,"
            "acc_calls,acc_items,acc_ticks,commit_calls,commit_ticks,fin_calls,fin_ticks");
        for (int s = 0; s < NSTAGE; s++) {
            for (int c = 0; c < NCTX; c++)
                put(buf, sizeof buf, &len, ",%s@%s_calls,%s@%s_ticks",
                    stage_name[s], ctx_name[c], stage_name[s], ctx_name[c]);
            put(buf, sizeof buf, &len, ",%s@nested_calls,%s@nested_ticks", stage_name[s], stage_name[s]);
        }
        put(buf, sizeof buf, &len, "\n");
        header_done = 1;
    }
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
    put(buf, sizeof buf, &len, "ABLSNAP,%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64,
        mode_name[abl_mode], verifies, ld(&blst_top_verify), rd(),
        (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec);
    put(buf, sizeof buf, &len, ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64,
        ld(&ph_calls), ld(&ph_ticks[0]), ld(&ph_ticks[1]), ld(&ph_ticks[2]), ld(&ph_ticks[3]));
    put(buf, sizeof buf, &len, ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64,
        ld(&acc_ctr.calls), ld(&acc_items), ld(&acc_ctr.ticks), ld(&commit_ctr.calls),
        ld(&commit_ctr.ticks), ld(&fin_ctr.calls), ld(&fin_ctr.ticks));
    for (int s = 0; s < NSTAGE; s++) {
        for (int c = 0; c < NCTX; c++)
            put(buf, sizeof buf, &len, ",%" PRIu64 ",%" PRIu64, ld(&top_ctr[s][c].calls), ld(&top_ctr[s][c].ticks));
        put(buf, sizeof buf, &len, ",%" PRIu64 ",%" PRIu64, ld(&nested_ctr[s].calls), ld(&nested_ctr[s].ticks));
    }
    put(buf, sizeof buf, &len, "\n");
    write_all(buf, len);
    pthread_mutex_unlock(&snap_lock);
}
static void top_verify_done(int blst_backend)
{
    uint64_t v = __atomic_add_fetch(&top_verify, 1, __ATOMIC_RELAXED);
    if (blst_backend) __atomic_fetch_add(&blst_top_verify, 1, __ATOMIC_RELAXED);
    if (v % snap_every == 0) snapshot(v);
}

/* Stage wrappers.  Prototypes are checked against the library headers. */
#define WRAP_RET(ret, name, params, args)                                      \
    ret __real_##name params;                                                  \
    ret __wrap_##name params;                                                  \
    ret __wrap_##name params                                                   \
    {                                                                          \
        uint64_t t0;                                                           \
        int top = stage_enter(&t0);                                            \
        ret r = __real_##name args;                                            \
        stage_leave(S_##name, top, t0);                                        \
        return r;                                                              \
    }                                                                          \
    _Static_assert(__builtin_types_compatible_p(__typeof__(__wrap_##name),    \
                                                __typeof__(name)), #name);
#define WRAP_VOID(name, params, args)                                          \
    void __real_##name params;                                                 \
    void __wrap_##name params;                                                 \
    void __wrap_##name params                                                  \
    {                                                                          \
        uint64_t t0;                                                           \
        int top = stage_enter(&t0);                                            \
        __real_##name args;                                                    \
        stage_leave(S_##name, top, t0);                                        \
    }                                                                          \
    _Static_assert(__builtin_types_compatible_p(__typeof__(__wrap_##name),    \
                                                __typeof__(name)), #name);

typedef const unsigned char *const cmsgp;

WRAP_RET(uint64_t, avxpos4_p2s_uncompress_batch8_v8x, (blst_p2_affine *o, const uint8_t *i, size_t n), (o, i, n))
WRAP_RET(uint64_t, avxpos4_p2s_uncompress_batch4_v4x, (blst_p2_affine *o, const uint8_t *i, size_t n), (o, i, n))
WRAP_RET(uint64_t, avxpos4_p2s_uncompress_batch2_v2x, (blst_p2_affine *o, const uint8_t *i, size_t n), (o, i, n))
WRAP_RET(BLST_ERROR, blst_p2_uncompress, (blst_p2_affine *o, const byte i[96]), (o, i))
WRAP_RET(uint64_t, avxpos4_p2_affines_groupcheck_batch8, (const blst_p2_affine *p, size_t n), (p, n))
WRAP_RET(uint64_t, avxpos4_p2_affines_groupcheck_batch4, (const blst_p2_affine *p, size_t n), (p, n))
WRAP_RET(uint64_t, avxpos4_p2_affines_groupcheck_batch2, (const blst_p2_affine *p, size_t n), (p, n))
WRAP_RET(uint64_t, avxpos4_p2_affine_groupcheck1_compat, (const blst_p2_affine *p), (p))
WRAP_RET(uint64_t, avxpos4_p1_affines_groupcheck_batch8, (const blst_p1_affine *p, size_t n), (p, n))
WRAP_RET(uint64_t, avxpos4_p1_affines_groupcheck_batch4, (const blst_p1_affine *p, size_t n), (p, n))
WRAP_RET(uint64_t, avxpos4_p1_affines_groupcheck_batch2, (const blst_p1_affine *p, size_t n), (p, n))
WRAP_RET(uint64_t, avxpos4_p1_affine_groupcheck1_compat, (const blst_p1_affine *p), (p))
WRAP_VOID(avxpos4_hash_to_g2_8x,
          (blst_p2 o[8], cmsgp m[8], const size_t ml[8], const unsigned char *d, size_t dl, cmsgp a[8], const size_t al[8]),
          (o, m, ml, d, dl, a, al))
WRAP_VOID(avxpos4_hash_to_g2_4x,
          (blst_p2 o[4], cmsgp m[4], const size_t ml[4], const unsigned char *d, size_t dl, cmsgp a[4], const size_t al[4]),
          (o, m, ml, d, dl, a, al))
WRAP_VOID(avxpos4_hash_to_g2_2x,
          (blst_p2 o[2], cmsgp m[2], const size_t ml[2], const unsigned char *d, size_t dl, cmsgp a[2], const size_t al[2]),
          (o, m, ml, d, dl, a, al))
WRAP_VOID(avxpos4_hash_to_g2_1x,
          (blst_p2 *o, const unsigned char *m, size_t ml, const unsigned char *d, size_t dl, const unsigned char *a, size_t al),
          (o, m, ml, d, dl, a, al))
WRAP_VOID(blst_p2s_to_affine, (blst_p2_affine o[], const blst_p2 *const p[], size_t n), (o, p, n))
WRAP_VOID(blst_p2_to_affine, (blst_p2_affine *o, const blst_p2 *p), (o, p))
WRAP_RET(int, avxpos4_p2_affine_pmul_sum8, (blst_p2 *o, const blst_p2_affine p[8], const uint8_t *const s[8], size_t b), (o, p, s, b))
WRAP_RET(int, avxpos4_p2_affine_pmul_sum4, (blst_p2 *o, const blst_p2_affine p[4], const uint8_t *const s[4], size_t b), (o, p, s, b))
WRAP_RET(int, avxpos4_p2_affine_pmul_sum2, (blst_p2 *o, const blst_p2_affine p[2], const uint8_t *const s[2], size_t b), (o, p, s, b))
WRAP_VOID(avxpos4_p2_affine_pmul1_compat, (blst_p2 *o, const blst_p2_affine *p, const uint8_t *s, size_t b), (o, p, s, b))
WRAP_RET(int, avxpos4_p2_affine_pmul8, (blst_p2 o[8], const blst_p2_affine p[8], const uint8_t *const s[8], size_t b), (o, p, s, b))
WRAP_RET(int, avxpos4_p1_affine_pmul8, (blst_p1 o[8], const blst_p1_affine p[8], const uint8_t *const s[8], size_t b), (o, p, s, b))
WRAP_RET(int, avxpos4_p1_affine_pmul4, (blst_p1 o[4], const blst_p1_affine p[4], const uint8_t *const s[4], size_t b), (o, p, s, b))
WRAP_RET(int, avxpos4_p1_affine_pmul2, (blst_p1 o[2], const blst_p1_affine p[2], const uint8_t *const s[2], size_t b), (o, p, s, b))
WRAP_VOID(avxpos4_p1_affine_pmul1_compat, (blst_p1 *o, const blst_p1_affine *p, const uint8_t *s, size_t b), (o, p, s, b))
WRAP_VOID(blst_p1s_to_affine, (blst_p1_affine o[], const blst_p1 *const p[], size_t n), (o, p, n))
WRAP_VOID(blst_p1_to_affine, (blst_p1_affine *o, const blst_p1 *p), (o, p))
WRAP_RET(int, avxpos4_miller_loop_n, (blst_fp12 *o, const blst_p2_affine *q, const blst_p1_affine *p, size_t n), (o, q, p, n))
WRAP_RET(int, avxpos4_miller_loop_1, (blst_fp12 *o, const blst_p2_affine *q, const blst_p1_affine *p), (o, q, p))
WRAP_RET(int, avxpos4_fp12_mul, (blst_fp12 *o, const blst_fp12 *a, const blst_fp12 *b), (o, a, b))
WRAP_RET(int, avxpos4_fp12_finalverify, (const blst_fp12 *a, const blst_fp12 *b), (a, b))
WRAP_RET(BLST_ERROR, blst_pairing_merge, (blst_pairing *c, const blst_pairing *c1), (c, c1))
WRAP_RET(BLST_ERROR, blst_pairing_chk_n_mul_n_aggr_pk_in_g1,
         (blst_pairing *c, const blst_p1_affine *pk, _Bool pkg, const blst_p2_affine *sig, _Bool sigg,
          const byte *sc, size_t nb, const byte *m, size_t ml, const byte *a, size_t al),
         (c, pk, pkg, sig, sigg, sc, nb, m, ml, a, al))
WRAP_VOID(blst_pairing_commit, (blst_pairing *c), (c))

/* Context initialisation also opens the per-call wall-phase window. */
void __real_blst_pairing_init(blst_pairing *c, _Bool h, const byte *d, size_t dl);
void __wrap_blst_pairing_init(blst_pairing *c, _Bool h, const byte *d, size_t dl);
void __wrap_blst_pairing_init(blst_pairing *c, _Bool h, const byte *d, size_t dl)
{
    uint64_t t0;
    int top = stage_enter(&t0);
    amin(&ph_first_init, t0);
    __real_blst_pairing_init(c, h, d, dl);
    stage_leave(S_blst_pairing_init, top, t0);
}
_Static_assert(__builtin_types_compatible_p(__typeof__(__wrap_blst_pairing_init),
                                            __typeof__(blst_pairing_init)), "blst_pairing_init");

/* BLST final verification is the top-level verify of the Prysm/blst backend
 * (arm 1) when it is not reached from the opt final-verify wrapper. */
_Bool __real_blst_pairing_finalverify(const blst_pairing *c, const blst_fp12 *g);
_Bool __wrap_blst_pairing_finalverify(const blst_pairing *c, const blst_fp12 *g);
_Bool __wrap_blst_pairing_finalverify(const blst_pairing *c, const blst_fp12 *g)
{
    uint64_t t0;
    int outside = tl_ctx != CTX_FIN;
    int top = stage_enter(&t0);
    _Bool r = __real_blst_pairing_finalverify(c, g);
    stage_leave(S_blst_pairing_finalverify, top, t0);
    if (outside) {
        abl_ensure();
        top_verify_done(1);
    }
    return r;
}
_Static_assert(__builtin_types_compatible_p(__typeof__(__wrap_blst_pairing_finalverify),
                                            __typeof__(blst_pairing_finalverify)), "blst_pairing_finalverify");
#endif /* ABL_STAGE_TIMING */

/* ------------------------------------------------------------------ */
/* The three opt VMS entry points (always wrapped).                    */
/* ------------------------------------------------------------------ */
BLST_ERROR __real_avxpos4_vms8_accumulate(blst_pairing *ctx, const blst_p1_affine *pk, size_t pkg,
                                          const uint8_t *sig96, size_t sigg, const uint8_t *msg32,
                                          const uint8_t *sc64, size_t n);
void __real_avxpos4_vms8_commit(blst_pairing *ctx);
int __real_avxpos4_vms8_finalverify(const blst_pairing *ctx);

BLST_ERROR __wrap_avxpos4_vms8_accumulate(blst_pairing *ctx, const blst_p1_affine *pk, size_t pkg,
                                          const uint8_t *sig96, size_t sigg, const uint8_t *msg32,
                                          const uint8_t *sc64, size_t n);
void __wrap_avxpos4_vms8_commit(blst_pairing *ctx);
int __wrap_avxpos4_vms8_finalverify(const blst_pairing *ctx);
_Static_assert(__builtin_types_compatible_p(__typeof__(__wrap_avxpos4_vms8_accumulate),
                                            __typeof__(avxpos4_vms8_accumulate)), "accumulate");
_Static_assert(__builtin_types_compatible_p(__typeof__(__wrap_avxpos4_vms8_commit),
                                            __typeof__(avxpos4_vms8_commit)), "commit");
_Static_assert(__builtin_types_compatible_p(__typeof__(__wrap_avxpos4_vms8_finalverify),
                                            __typeof__(avxpos4_vms8_finalverify)), "finalverify");

static BLST_ERROR accumulate_mode(blst_pairing *ctx, const blst_p1_affine *pk, size_t pkg,
                                  const uint8_t *sig96, size_t sigg, const uint8_t *msg32,
                                  const uint8_t *sc64, size_t n)
{
    BLST_ERROR e = BLST_SUCCESS;
    /* Degenerate arguments keep the production return codes. */
    if (abl_mode == MODE_NATIVE || !ctx || !pk || !sig96 || !msg32 || !sc64 || n == 0)
        return __real_avxpos4_vms8_accumulate(ctx, pk, pkg, sig96, sigg, msg32, sc64, n);
    if (abl_mode == MODE_WIDTH1) {
        for (size_t i = 0; i < n && e == BLST_SUCCESS; i++)
            e = __real_avxpos4_vms8_accumulate(ctx, pk + i, pkg, sig96 + 96 * i, sigg,
                                               msg32 + 32 * i, sc64 + 8 * i, 1);
        return e;
    }
    for (size_t i = 0; i < n && e == BLST_SUCCESS; i++) {
        blst_p2_affine sig;
        e = blst_p2_uncompress(&sig, sig96 + 96 * i);
        if (e == BLST_SUCCESS)
            e = blst_pairing_chk_n_mul_n_aggr_pk_in_g1(ctx, pk + i, pkg != 0, &sig, sigg != 0,
                                                      sc64 + 8 * i, 64, msg32 + 32 * i, 32, NULL, 0);
    }
    return e;
}

BLST_ERROR __wrap_avxpos4_vms8_accumulate(blst_pairing *ctx, const blst_p1_affine *pk, size_t pkg,
                                          const uint8_t *sig96, size_t sigg, const uint8_t *msg32,
                                          const uint8_t *sc64, size_t n)
{
    abl_ensure();
#if ABL_STAGE_TIMING
    int prev = tl_ctx;
    tl_ctx = CTX_ACC;
    uint64_t t0 = rd();
    BLST_ERROR e = accumulate_mode(ctx, pk, pkg, sig96, sigg, msg32, sc64, n);
    uint64_t t1 = rd();
    add(&acc_ctr, t1 - t0);
    __atomic_fetch_add(&acc_items, n, __ATOMIC_RELAXED);
    amin(&ph_acc_first, t0);
    amax(&ph_acc_last, t1);
    tl_ctx = prev;
    return e;
#else
    return accumulate_mode(ctx, pk, pkg, sig96, sigg, msg32, sc64, n);
#endif
}

void __wrap_avxpos4_vms8_commit(blst_pairing *ctx)
{
    abl_ensure();
#if ABL_STAGE_TIMING
    int prev = tl_ctx;
    tl_ctx = CTX_COMMIT;
    uint64_t t0 = rd();
#endif
    if (abl_mode == MODE_BLST) {
        if (ctx) blst_pairing_commit(ctx);
    } else {
        __real_avxpos4_vms8_commit(ctx);
    }
#if ABL_STAGE_TIMING
    add(&commit_ctr, rd() - t0);
    tl_ctx = prev;
#endif
}

int __wrap_avxpos4_vms8_finalverify(const blst_pairing *ctx)
{
    int r;
    abl_ensure();
#if ABL_STAGE_TIMING
    int prev = tl_ctx;
    tl_ctx = CTX_FIN;
    uint64_t t0 = rd();
#endif
    /* bridge4.c opt_finalverify commits (wrapped above) before this call. */
    if (abl_mode == MODE_BLST)
        r = ctx ? (int)blst_pairing_finalverify(ctx, NULL) : 0;
    else
        r = __real_avxpos4_vms8_finalverify(ctx);
#if ABL_STAGE_TIMING
    uint64_t t1 = rd();
    add(&fin_ctr, t1 - t0);
    tl_ctx = prev;
    uint64_t first = ld(&ph_first_init), af = ld(&ph_acc_first), al = ld(&ph_acc_last);
    if (first != UINT64_MAX && af != UINT64_MAX && first <= af && af <= al && al <= t0) {
        __atomic_fetch_add(&ph_ticks[0], af - first, __ATOMIC_RELAXED);
        __atomic_fetch_add(&ph_ticks[1], al - af, __ATOMIC_RELAXED);
        __atomic_fetch_add(&ph_ticks[2], t0 - al, __ATOMIC_RELAXED);
        __atomic_fetch_add(&ph_ticks[3], t1 - t0, __ATOMIC_RELAXED);
        __atomic_fetch_add(&ph_calls, 1, __ATOMIC_RELAXED);
    }
    __atomic_store_n(&ph_first_init, UINT64_MAX, __ATOMIC_RELAXED);
    __atomic_store_n(&ph_acc_first, UINT64_MAX, __ATOMIC_RELAXED);
    __atomic_store_n(&ph_acc_last, 0, __ATOMIC_RELAXED);
    top_verify_done(0);
#endif
    return r;
}
