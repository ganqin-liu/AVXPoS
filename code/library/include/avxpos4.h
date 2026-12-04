#ifndef AVXPOS4_H
#define AVXPOS4_H

#include <stddef.h>
#include <stdint.h>

/* Experimental native AVX-512IFMA kernels. Every input digit is < 2^radix;
 * each component is in [0,16p), each output component in [0,2p).
 * Montgomery R = 2^(8*radix). Exact out==a, out==b and a==b are supported;
 * other partial overlaps are outside the interface. Square ignores b.
 * fp_8x1:       [limb][instance], 8 instances, 64 words.
 * fp_4x1/2x1:  [limb][instance], 4/2 instances, 32/16 words, YMM/XMM.
 * fp2_8x1x1:   [component][limb][instance], 8 instances, 128 words.
 * fp2_4x2x1:   [limb][instance][component], 4 instances, 64 words.
 * fp2_2x2x1:   [limb][instance][component], 2 instances, 32 words.
 * fp_4x2/2x2:  [limb%4][instance][limb/4], 4/2 instances, 32/16 words.
 * fp2_2x2x2:   [limb%4][instance][component][limb/4], 2 instances, 32 words.
 * fp2_2x4x1:   [limb][instance][re,ignored,im,ignored], 2 instances, 64 words.
 * fp2_1x4x2:   [limb%4][re_lo,re_hi,ignored,ignored,im_lo,im_hi,ignored,ignored],
 *              1 instance, 32 words. Sparse output slots are always zero.
 * Buffers need only uint64_t alignment; loads/stores are unaligned SIMD.
 */
typedef void (*avxpos4_fn)(uint64_t *out, const uint64_t *a, const uint64_t *b);

typedef struct {
    const char *name, *layout, *operation, *organization, *inner, *placement, *implementation_kind;
    unsigned radix, vector_bits, instances, components, words, paired, limb_split, component_stride;
    avxpos4_fn run;
} avxpos4_kernel;

extern const avxpos4_kernel avxpos4_kernels[];
extern const size_t avxpos4_kernel_count;
int avxpos4_cpu_supports_ifma(void);
size_t avxpos4_word(const avxpos4_kernel *k, unsigned instance,
                  unsigned component, unsigned limb);

/* Boundary reference: canonical six-word little-endian Montgomery-384
 * values, eight independent instances. radix must be 51 or 52.
 * These include both repacking and a Montgomery-factor conversion.
 * Input/output boundary buffers must be disjoint from the SIMD buffer.
 * Return -1 for an unsupported radix, 0 on success.
 */
int avxpos4_from_mont384(uint64_t out[64], const uint64_t in[8][6], unsigned radix);
int avxpos4_to_mont384(uint64_t out[8][6], const uint64_t in[64], unsigned radix);

#endif
