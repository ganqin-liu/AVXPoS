#ifndef AVXPOS4_PAIRING_R52_LINEAR_H
#define AVXPOS4_PAIRING_R52_LINEAR_H
#include <immintrin.h>
#include <stdint.h>

/* Single-pass mixed add/sub of the submitted R48 assa_fp2_4x2x1w /
 * asx4_fp_8x1w (fp12_avx.c:8,3015), with p -> 2p and radix 48 -> 52:
 *   r = add_lane ? a+b : a;  r -= add_lane ? 2p : b;   (a+b-2p or a-b)
 *   one signed sign chain; r += 2p & sign; one signed carry chain.
 * Inputs: normalized digits (<2^52), values in [0,2p). The result is the
 * unique normalized representative in [0,2p), i.e. bitwise what full
 * add + full sub + select produced. All inputs are read before the output
 * is written, so o may alias a or b. Lanes are independent. */
static const uint64_t r52_lin_2p[8] = {
    UINT64_C(0xdffffffff5556), UINT64_C(0xfd62a7ffff73f), UINT64_C(0xd61ec483d57ff),
    UINT64_C(0x257ece61a541e), UINT64_C(0xec8ee9709e70a), UINT64_C(0x374f6c869759a),
    UINT64_C(0x3d472ffcd3496), UINT64_C(0x34022)};

/* Eight lanes per digit (ZMM), eight digits; `add` selects add lanes. */
static inline void r52_mixed8(uint64_t *o, const uint64_t *a, const uint64_t *b, uint8_t add)
{
    const __mmask8 m = (__mmask8)add;
    const __m512i mask = _mm512_set1_epi64(UINT64_C(0xfffffffffffff));
    __m512i r[8];
    for (unsigned i = 0; i < 8; i++) {
        const __m512i x = _mm512_loadu_si512(a + 8 * i), y = _mm512_loadu_si512(b + 8 * i);
        const __m512i p = _mm512_set1_epi64((long long)r52_lin_2p[i]);
        r[i] = _mm512_sub_epi64(_mm512_mask_add_epi64(x, m, x, y), _mm512_mask_blend_epi64(m, y, p));
    }
    __m512i t = r[0];
    for (unsigned i = 1; i < 8; i++) t = _mm512_add_epi64(r[i], _mm512_srai_epi64(t, 52));
    const __m512i sign = _mm512_srai_epi64(t, 63);
    for (unsigned i = 0; i < 8; i++)
        r[i] = _mm512_add_epi64(r[i], _mm512_and_si512(sign, _mm512_set1_epi64((long long)r52_lin_2p[i])));
    for (unsigned i = 0; i < 7; i++) {
        r[i + 1] = _mm512_add_epi64(r[i + 1], _mm512_srai_epi64(r[i], 52));
        r[i] = _mm512_and_si512(r[i], mask);
    }
    for (unsigned i = 0; i < 8; i++) _mm512_storeu_si512(o + 8 * i, r[i]);
}

/* Four lanes per digit (YMM), eight digits; `add` uses bits 0..3. */
static inline void r52_mixed4(uint64_t *o, const uint64_t *a, const uint64_t *b, uint8_t add)
{
    const __mmask8 m = (__mmask8)(add & 0xf);
    const __m256i mask = _mm256_set1_epi64x(UINT64_C(0xfffffffffffff));
    __m256i r[8];
    for (unsigned i = 0; i < 8; i++) {
        const __m256i x = _mm256_loadu_si256((const __m256i *)(const void *)(a + 4 * i));
        const __m256i y = _mm256_loadu_si256((const __m256i *)(const void *)(b + 4 * i));
        const __m256i p = _mm256_set1_epi64x((long long)r52_lin_2p[i]);
        r[i] = _mm256_sub_epi64(_mm256_mask_add_epi64(x, m, x, y), _mm256_mask_blend_epi64(m, y, p));
    }
    __m256i t = r[0];
    for (unsigned i = 1; i < 8; i++) t = _mm256_add_epi64(r[i], _mm256_srai_epi64(t, 52));
    const __m256i sign = _mm256_srai_epi64(t, 63);
    for (unsigned i = 0; i < 8; i++)
        r[i] = _mm256_add_epi64(r[i], _mm256_and_si256(sign, _mm256_set1_epi64x((long long)r52_lin_2p[i])));
    for (unsigned i = 0; i < 7; i++) {
        r[i + 1] = _mm256_add_epi64(r[i + 1], _mm256_srai_epi64(r[i], 52));
        r[i] = _mm256_and_si256(r[i], mask);
    }
    for (unsigned i = 0; i < 8; i++) _mm256_storeu_si256((__m256i *)(void *)(o + 4 * i), r[i]);
}
#endif
