#ifndef AVXPOS4_SUBGROUP4_INTERNAL_H
#define AVXPOS4_SUBGROUP4_INTERNAL_H
#include "avxpos4_subgroup4.h"
/* Fixed |x| chains and twist psi on all curve points; exact aliases. */
void avxpos4_r52_g1_jac4_mul_abs_x(avxpos4_g1_jac4 *out,const avxpos4_g1_jac4 *in);
void avxpos4_r52_g2_jac4_mul_abs_x(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *in);
void avxpos4_r52_g2_jac4_psi(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *in);
#endif
