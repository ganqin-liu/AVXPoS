#include "avxpos4.h"
#include "blst.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t state = UINT64_C(0x20261003b157c0de);
static uint64_t random64(void)
{
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    uint64_t compared = 0;
    for (size_t ki = 0; ki < avxpos4_kernel_count; ++ki) {
        const avxpos4_kernel *k = &avxpos4_kernels[ki];
        for (unsigned trial = 0; trial < 64; ++trial) {
            blst_fp2 a[8], b[8], want[8];
            uint64_t inputs[2][2][8][6], converted[2][2][64];
            uint64_t ka[128] = {0}, kb[128] = {0}, kr[128];
            for (unsigned lane = 0; lane < 8; ++lane) {
                for (unsigned c = 0; c < 2; ++c) {
                    uint64_t x[6], y[6];
                    for (unsigned i = 0; i < 6; ++i) { x[i] = random64(); y[i] = random64(); }
                    x[5] &= UINT64_C(0x0fffffffffffffff);
                    y[5] &= UINT64_C(0x0fffffffffffffff);
                    if (trial == 0) memset(x, 0, sizeof(x));
                    blst_fp_from_uint64(&a[lane].fp[c], x);
                    blst_fp_from_uint64(&b[lane].fp[c], y);
                    memcpy(inputs[0][c][lane], a[lane].fp[c].l, sizeof(x));
                    memcpy(inputs[1][c][lane], b[lane].fp[c].l, sizeof(y));
                }
                if (k->components == 1) {
                    if (!strcmp(k->operation, "sqr")) blst_fp_sqr(&want[lane].fp[0], &a[lane].fp[0]);
                    else blst_fp_mul(&want[lane].fp[0], &a[lane].fp[0], &b[lane].fp[0]);
                } else {
                    if (!strcmp(k->operation, "sqr")) blst_fp2_sqr(&want[lane], &a[lane]);
                    else blst_fp2_mul(&want[lane], &a[lane], &b[lane]);
                }
            }
            for (unsigned ab = 0; ab < 2; ++ab)
                for (unsigned c = 0; c < k->components; ++c)
                    if (avxpos4_from_mont384(converted[ab][c], inputs[ab][c], k->radix)) abort();
            for (unsigned lane = 0; lane < k->instances; ++lane)
                for (unsigned c = 0; c < k->components; ++c)
                    for (unsigned limb = 0; limb < 8; ++limb) {
                        size_t pos = avxpos4_word(k, lane, c, limb);
                        ka[pos] = converted[0][c][limb*8+lane];
                        kb[pos] = converted[1][c][limb*8+lane];
                    }
            k->run(kr, ka, kb);
            for (unsigned c = 0; c < k->components; ++c) {
                uint64_t wide[64] = {0}, mont[8][6];
                for (unsigned lane = 0; lane < k->instances; ++lane)
                    for (unsigned limb = 0; limb < 8; ++limb)
                        wide[limb*8+lane] = kr[avxpos4_word(k, lane, c, limb)];
                if (avxpos4_to_mont384(mont, wide, k->radix)) abort();
                for (unsigned lane = 0; lane < k->instances; ++lane) {
                    blst_fp actual;
                    uint64_t x[6], y[6];
                    memcpy(actual.l, mont[lane], sizeof(actual.l));
                    blst_uint64_from_fp(x, &actual);
                    blst_uint64_from_fp(y, &want[lane].fp[c]);
                    if (memcmp(x, y, sizeof(x))) {
                        fprintf(stderr, "FAIL BLST %s trial=%u lane=%u component=%u\n", k->name, trial, lane, c);
                        return 1;
                    }
                    ++compared;
                }
            }
        }
    }
    printf("PASS BLST: %zu kernels; %" PRIu64 " lane/components through Montgomery-384 boundaries\n",
           avxpos4_kernel_count, compared);
    return 0;
}
