#ifndef AVXPOS4_JACOBIAN8_H
#define AVXPOS4_JACOBIAN8_H
#include "avxpos4_point8.h"

/* Native eight-way Jacobian points: x=X/Z^2, y=Y/Z^3.
 * Same field/layout/radix/Montgomery contracts as point8, but DIFFERENT
 * coordinate semantics. Components are normalized and in [0,2p).
 * BLST-style infinity sentinel: any Z==0 mod p, with X/Y ignored.
 * Supports all valid finite curve points, equal/opposite points, infinity,
 * exact out==a/out==b/a==b aliases; no partial overlaps or input validation.
 * Add computes equality/infinity masks in every call, without value branches.
 * Buffers need uint64_t alignment only. No conversion or CPU dispatch.
 */
typedef struct { uint64_t x[64],y[64],z[64]; } avxpos4_g1_jac8;
typedef struct { uint64_t x[128],y[128],z[128]; } avxpos4_g2_jac8;
typedef struct {
    const char *name,*operation,*formula,*sop;
    unsigned radix,group,words;
    avxpos4_fn run;
} avxpos4_jacobian8_kernel;
extern const avxpos4_jacobian8_kernel avxpos4_jacobian8_kernels[];
extern const size_t avxpos4_jacobian8_kernel_count;

const avxpos4_jacobian8_kernel *avxpos4_jacobian8_select(unsigned group,unsigned radix,const char *operation);
int avxpos4_g1_jac8_add(avxpos4_g1_jac8 *,const avxpos4_g1_jac8 *,const avxpos4_g1_jac8 *,unsigned radix);
int avxpos4_g1_jac8_double(avxpos4_g1_jac8 *,const avxpos4_g1_jac8 *,unsigned radix);
int avxpos4_g2_jac8_add(avxpos4_g2_jac8 *,const avxpos4_g2_jac8 *,const avxpos4_g2_jac8 *,unsigned radix);
int avxpos4_g2_jac8_double(avxpos4_g2_jac8 *,const avxpos4_g2_jac8 *,unsigned radix);

/* Specialized ADD: in every lane, finite a and b must be unequal as curve
 * points, including when their Jacobian scales differ. Opposite points and
 * arbitrary infinity sentinels are supported. The caller proves this domain;
 * no equality check or doubling fallback occurs. All field/alias contracts
 * above remain, except finite a==b is outside this operation's domain.
 * This does not change the complete *_jac8_add interfaces above.
 */
extern const avxpos4_jacobian8_kernel avxpos4_jacobian8_add_kernels[];
extern const size_t avxpos4_jacobian8_add_kernel_count;
const avxpos4_jacobian8_kernel *avxpos4_jacobian8_add_select(unsigned group,unsigned radix);
int avxpos4_g1_jac8_add_unequal(avxpos4_g1_jac8 *,const avxpos4_g1_jac8 *,const avxpos4_g1_jac8 *,unsigned radix);
int avxpos4_g2_jac8_add_unequal(avxpos4_g2_jac8 *,const avxpos4_g2_jac8 *,const avxpos4_g2_jac8 *,unsigned radix);
#endif
