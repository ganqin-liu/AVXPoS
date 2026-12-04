#ifndef AVXPOS4_POINT8_H
#define AVXPOS4_POINT8_H
#include "avxpos4.h"

/* Native eight-instance homogeneous coordinates: x=X/Z, y=Y/Z.
 * G1: y^2=x^3+4; G2: y^2=x^3+4(1+i), i^2=-1.
 * Each component has eight normalized radix-51/52 limbs, in Montgomery
 * R=2^(8*radix). Input and output components are in [0,2p).
 * Infinity is (0:Y:0), Y != 0 mod p; (0:0:0) is NOT a point.
 * Domain: valid points on these two curves, including O and points outside
 * the prime-order subgroups. These operations do not validate input points.
 * Exact out==a/out==b/a==b aliases are supported. No partial overlaps.
 * Layout: [coordinate][component][limb][instance]; no padded lanes.
 */
typedef struct { uint64_t x[64], y[64], z[64]; } avxpos4_g1_8;
typedef struct { uint64_t x[128], y[128], z[128]; } avxpos4_g2_8;
typedef void (*avxpos4_sop_fn)(uint64_t *, const uint64_t *, const uint64_t *,
                              const uint64_t *, const uint64_t *);

/* Point-specific field schedules: M/SOP inputs <256p, output <2p;
 * square retains the existing <16p contract. All digits are normalized.
 * SOP computes (a*b+c*d)/R, with Fp2 products where components==2.
 * Every exact output/input alias is supported, including repeated inputs.
 */
typedef struct {
    const char *name;
    unsigned radix, components;
    avxpos4_fn mul, sqr;
} avxpos4_point8_field;
typedef struct {
    const char *name, *organization, *inner, *placement;
    unsigned radix, components;
    avxpos4_sop_fn run;
} avxpos4_sop_kernel;
typedef struct {
    const char *name, *operation, *sop;
    unsigned radix, group, words;
    avxpos4_fn run;
} avxpos4_point8_kernel;
extern const avxpos4_point8_field avxpos4_point8_fields[4];
extern const avxpos4_sop_kernel avxpos4_sop_kernels[];
extern const size_t avxpos4_sop_kernel_count;
extern const avxpos4_point8_kernel avxpos4_point8_kernels[];
extern const size_t avxpos4_point8_kernel_count;

/* Selection is recorded from complete point chains on the measured host.
 * Returns NULL on unsupported group/radix/operation. No CPU dispatch.
 * Typed operations below return 0, or -1 for an unsupported radix.
 * Radix must match the existing coordinate representation; no conversion
 * or CPU-feature check is performed inside the hot point operations.
 */
const avxpos4_point8_kernel *avxpos4_point8_select(unsigned group, unsigned radix,
                                                const char *operation);
int avxpos4_g1_8_add(avxpos4_g1_8 *, const avxpos4_g1_8 *, const avxpos4_g1_8 *, unsigned radix);
int avxpos4_g1_8_double(avxpos4_g1_8 *, const avxpos4_g1_8 *, unsigned radix);
int avxpos4_g2_8_add(avxpos4_g2_8 *, const avxpos4_g2_8 *, const avxpos4_g2_8 *, unsigned radix);
int avxpos4_g2_8_double(avxpos4_g2_8 *, const avxpos4_g2_8 *, unsigned radix);
#endif
