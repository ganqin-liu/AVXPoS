#include "blst.h"
#include "fp12_avx.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

extern uint64_t read_tsc(void);

static const uint8_t kDst[] = "BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_";
static volatile uint64_t dudect_sink;

typedef struct
{
    size_t n;
    blst_p1_affine *pks;
    uint8_t *sigs96;
    uint8_t *msgs32;
    uint8_t *fixed_scalars64;
    uint8_t *work_scalars64;
} mav_dudect_inputs;

typedef struct
{
    uint64_t n;
    long double mean;
    long double m2;
} online_stats;

static uint64_t splitmix64_next(uint64_t *state)
{
    uint64_t z;

    *state += UINT64_C(0x9e3779b97f4a7c15);
    z = *state;
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return z ^ (z >> 31);
}

static size_t env_size(const char *name, size_t defval)
{
    const char *s = getenv(name);
    char *end = NULL;
    unsigned long long v;

    if (s == NULL || *s == '\0')
        return defval;
    v = strtoull(s, &end, 10);
    if (end == s || *end != '\0' || v == 0)
        return defval;
    return (size_t)v;
}

static double env_double(const char *name, double defval)
{
    const char *s = getenv(name);
    char *end = NULL;
    double v;

    if (s == NULL || *s == '\0')
        return defval;
    v = strtod(s, &end);
    if (end == s || *end != '\0' || v <= 0.0)
        return defval;
    return v;
}

static uint64_t env_u64(const char *name, uint64_t defval)
{
    const char *s = getenv(name);
    char *end = NULL;
    unsigned long long v;

    if (s == NULL || *s == '\0')
        return defval;
    v = strtoull(s, &end, 0);
    if (end == s || *end != '\0')
        return defval;
    return (uint64_t)v;
}

static void stats_push(online_stats *s, uint64_t x)
{
    long double dx;
    long double dx2;

    s->n++;
    dx = (long double)x - s->mean;
    s->mean += dx / (long double)s->n;
    dx2 = (long double)x - s->mean;
    s->m2 += dx * dx2;
}

static long double stats_var(const online_stats *s)
{
    if (s->n < 2)
        return 0.0L;
    return s->m2 / (long double)(s->n - 1);
}

static void scalar_to_be32(uint8_t out[32], uint64_t n)
{
    memset(out, 0, 32);
    for (int i = 0; i < 8; i++)
        out[31 - i] = (uint8_t)((n >> (8 * i)) & 0xffu);
}

static void fill_fixed_scalar(uint8_t out[8], size_t idx)
{
    uint64_t x = UINT64_C(0xd1b54a32d192ed03) ^ ((uint64_t)idx * UINT64_C(0x9e3779b97f4a7c15));

    for (int i = 0; i < 8; i++)
        out[i] = (uint8_t)(x >> (8 * i));
    if (x == 0)
        out[0] = 1;
}

static void fill_random_scalar(uint8_t out[8], uint64_t *rng)
{
    uint64_t x = splitmix64_next(rng);

    if (x == 0)
        x = 1;
    for (int i = 0; i < 8; i++)
        out[i] = (uint8_t)(x >> (8 * i));
}

static int alloc_inputs(mav_dudect_inputs *in, size_t n)
{
    memset(in, 0, sizeof(*in));
    in->n = n;
    in->pks = calloc(n, sizeof(*in->pks));
    in->sigs96 = calloc(n, 96);
    in->msgs32 = calloc(n, 32);
    in->fixed_scalars64 = calloc(n, 8);
    in->work_scalars64 = calloc(n, 8);

    return in->pks != NULL && in->sigs96 != NULL && in->msgs32 != NULL &&
           in->fixed_scalars64 != NULL && in->work_scalars64 != NULL;
}

static void free_inputs(mav_dudect_inputs *in)
{
    free(in->pks);
    free(in->sigs96);
    free(in->msgs32);
    free(in->fixed_scalars64);
    free(in->work_scalars64);
    memset(in, 0, sizeof(*in));
}

static int prepare_inputs(mav_dudect_inputs *in)
{
    for (size_t i = 0; i < in->n; i++)
    {
        uint8_t ikm[32];
        uint8_t sk_seed[32];
        blst_scalar sk;
        blst_p1 pk_jac;
        blst_p2 hash_jac;
        blst_p2 sig_jac;

        scalar_to_be32(sk_seed, UINT64_C(0x100000000) + (uint64_t)i + 1);
        for (size_t j = 0; j < sizeof(ikm); j++)
        {
            uint64_t mix = (uint64_t)i * UINT64_C(0x51ed2705) + (uint64_t)j * UINT64_C(0x9e37);
            ikm[j] = (uint8_t)(0xa0u ^ (uint8_t)mix ^ sk_seed[j]);
        }
        for (size_t j = 0; j < 32; j++)
            in->msgs32[i * 32 + j] = (uint8_t)(0x30u + ((i * 17 + j * 13) & 0xffu));

        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_hash_to_g2(&hash_jac, in->msgs32 + i * 32, 32, kDst, sizeof(kDst) - 1, NULL, 0);
        blst_sk_to_pk_in_g1(&pk_jac, &sk);
        blst_sign_pk_in_g1(&sig_jac, &hash_jac, &sk);
        blst_p1_to_affine(&in->pks[i], &pk_jac);
        {
            blst_p2_affine sig_aff;
            blst_p2_to_affine(&sig_aff, &sig_jac);
            blst_p2_affine_compress(in->sigs96 + i * 96, &sig_aff);
        }
        fill_fixed_scalar(in->fixed_scalars64 + i * 8, i);
    }

    return 1;
}

static void set_class_scalars(mav_dudect_inputs *in, int label, uint64_t *rng)
{
    if (label == 0)
    {
        memcpy(in->work_scalars64, in->fixed_scalars64, in->n * 8);
        return;
    }

    for (size_t i = 0; i < in->n; i++)
        fill_random_scalar(in->work_scalars64 + i * 8, rng);
}

static blst_pairing *alloc_pairing_ctx(void)
{
    blst_pairing *ctx = malloc(blst_pairing_sizeof());
    return ctx;
}

static void init_pairing_ctx(blst_pairing *ctx)
{
    blst_pairing_init(ctx, 1, kDst, sizeof(kDst) - 1);
}

static BLST_ERROR run_mav_fused(blst_pairing *ctx, const mav_dudect_inputs *in)
{
    return pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(
        ctx,
        in->pks,
        0,
        in->sigs96,
        1,
        in->msgs32,
        in->work_scalars64,
        in->n);
}

static int validate_class(mav_dudect_inputs *in, blst_pairing *ctx, int label, uint64_t *rng)
{
    BLST_ERROR err;
    int ok;

    set_class_scalars(in, label, rng);
    init_pairing_ctx(ctx);
    err = run_mav_fused(ctx, in);
    if (err != BLST_SUCCESS)
    {
        fprintf(stderr, "validation failed: class=%d err=%d\n", label, err);
        return 0;
    }

    blst_pairing_commit(ctx);
    ok = pairing_finalverify_vec(ctx, NULL);
    dudect_sink ^= (uint64_t)ok;
    if (!ok)
        fprintf(stderr, "validation finalverify failed: class=%d\n", label);
    return ok != 0;
}

static uint8_t *make_labels(size_t traces, uint64_t *rng)
{
    uint8_t *labels = malloc(traces);
    size_t half = traces / 2;

    if (labels == NULL)
        return NULL;
    for (size_t i = 0; i < traces; i++)
        labels[i] = (uint8_t)(i >= half);

    for (size_t i = traces; i > 1; i--)
    {
        size_t j = (size_t)(splitmix64_next(rng) % i);
        uint8_t tmp = labels[i - 1];
        labels[i - 1] = labels[j];
        labels[j] = tmp;
    }
    return labels;
}

static int run_samples(mav_dudect_inputs *in, blst_pairing *ctx,
                       const uint8_t *labels, size_t traces,
                       size_t warmup, uint64_t *rng,
                       online_stats stats[2])
{
    for (size_t i = 0; i < warmup; i++)
    {
        int label = (int)(splitmix64_next(rng) & 1u);
        set_class_scalars(in, label, rng);
        init_pairing_ctx(ctx);
        BLST_ERROR err = run_mav_fused(ctx, in);
        if (err != BLST_SUCCESS)
        {
            fprintf(stderr, "warmup failed: err=%d\n", err);
            return 0;
        }
        dudect_sink ^= (uint64_t)((const volatile uint8_t *)ctx)[0];
    }

    for (size_t i = 0; i < traces; i++)
    {
        int label = labels[i];
        uint64_t start, end, cycles;
        BLST_ERROR err;

        set_class_scalars(in, label, rng);
        init_pairing_ctx(ctx);
        start = read_tsc();
        err = run_mav_fused(ctx, in);
        end = read_tsc();
        if (err != BLST_SUCCESS)
        {
            fprintf(stderr, "sample failed: i=%zu class=%d err=%d\n", i, label, err);
            return 0;
        }
        cycles = end - start;
        dudect_sink ^= cycles ^ (uint64_t)((const volatile uint8_t *)ctx)[0];
        stats_push(&stats[label], cycles);
    }

    return 1;
}

int main(void)
{
    size_t traces = env_size("TRACES", 100000);
    size_t warmup = env_size("WARMUP", 1000);
    size_t n = env_size("N", 8);
    double threshold = env_double("THRESHOLD", 10.0);
    uint64_t seed = env_u64("SEED", UINT64_C(0xdecafbad12345678));
    uint64_t rng = seed;
    mav_dudect_inputs in;
    blst_pairing *ctx = NULL;
    uint8_t *labels = NULL;
    online_stats stats[2] = {{0, 0.0L, 0.0L}, {0, 0.0L, 0.0L}};
    long double var0, var1, denom, t;
    int pass;
    time_t now;

    if (traces < 100)
        traces = 100;
    if (n == 0)
        n = 8;

    if (!alloc_inputs(&in, n))
    {
        fprintf(stderr, "failed to allocate inputs for n=%zu\n", n);
        free_inputs(&in);
        return 2;
    }
    if (!prepare_inputs(&in))
    {
        fprintf(stderr, "failed to prepare inputs\n");
        free_inputs(&in);
        return 2;
    }

    ctx = alloc_pairing_ctx();
    labels = make_labels(traces, &rng);
    if (ctx == NULL || labels == NULL)
    {
        fprintf(stderr, "failed to allocate ctx or labels\n");
        free(ctx);
        free(labels);
        free_inputs(&in);
        return 2;
    }

    if (!validate_class(&in, ctx, 0, &rng) || !validate_class(&in, ctx, 1, &rng))
    {
        free(ctx);
        free(labels);
        free_inputs(&in);
        return 2;
    }

    if (!run_samples(&in, ctx, labels, traces, warmup, &rng, stats))
    {
        free(ctx);
        free(labels);
        free_inputs(&in);
        return 2;
    }

    var0 = stats_var(&stats[0]);
    var1 = stats_var(&stats[1]);
    denom = sqrtl(var0 / (long double)stats[0].n + var1 / (long double)stats[1].n);
    t = denom == 0.0L ? 0.0L : (stats[0].mean - stats[1].mean) / denom;
    pass = fabsl(t) < (long double)threshold;
    now = time(NULL);

    printf("# MAV Dudect Report\n\n");
    printf("Generated: %s\n", asctime(gmtime(&now)));
    printf("## Configuration\n\n");
    printf("- Target: `pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec`\n");
    printf("- Class 0: fixed `scalars64`\n");
    printf("- Class 1: randomized `scalars64`\n");
    printf("- Fixed public inputs: PK affines, compressed signatures, messages, DST, n, groupcheck flags\n");
    printf("- n: `%zu`\n", n);
    printf("- traces: `%zu`\n", traces);
    printf("- warmup: `%zu`\n", warmup);
    printf("- seed: `0x%016llx`\n", (unsigned long long)seed);
    printf("- threshold: `%.3f`\n\n", threshold);

    printf("## Welch t-test\n\n");
    printf("| class | samples | mean cycles | variance |\n");
    printf("| --- | ---: | ---: | ---: |\n");
    printf("| fixed | %llu | %.3Lf | %.3Lf |\n",
           (unsigned long long)stats[0].n, stats[0].mean, var0);
    printf("| random | %llu | %.3Lf | %.3Lf |\n\n",
           (unsigned long long)stats[1].n, stats[1].mean, var1);
    printf("- t-statistic: `%.6Lf`\n", t);
    printf("- abs(t): `%.6Lf`\n", fabsl(t));
    printf("- result: `%s`\n", pass ? "PASS" : "FAIL");
    printf("- sink: `%llu`\n", (unsigned long long)dudect_sink);

    free(ctx);
    free(labels);
    free_inputs(&in);
    return pass ? 0 : 1;
}
