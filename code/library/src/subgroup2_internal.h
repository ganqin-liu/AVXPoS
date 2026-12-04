#ifndef AVXPOS4_SUBGROUP2_INTERNAL_H
#define AVXPOS4_SUBGROUP2_INTERNAL_H
#include "avxpos4_subgroup2.h"
/* Fixed |x| chains and twist psi on all curve points; exact aliases. */
void avxpos4_r52_g1_jac2_mul_abs_x(avxpos4_g1_jac2 *out,const avxpos4_g1_jac2 *in);
void avxpos4_r52_g2_jac2_mul_abs_x(avxpos4_g2_jac2 *out,const avxpos4_g2_jac2 *in);
void avxpos4_r52_g2_jac2_psi(avxpos4_g2_jac2 *out,const avxpos4_g2_jac2 *in);
#endif
