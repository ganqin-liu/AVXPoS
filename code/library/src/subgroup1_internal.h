#ifndef AVXPOS4_SUBGROUP1_INTERNAL_H
#define AVXPOS4_SUBGROUP1_INTERNAL_H
#include "avxpos4_subgroup1.h"
/* Fixed |x| chains and twist psi on all curve points; exact aliases. */
void avxpos4_r52_g1_jac1_mul_abs_x(avxpos4_g1_jac1 *out,const avxpos4_g1_jac1 *in);
void avxpos4_r52_g2_jac1_mul_abs_x(avxpos4_g2_jac1 *out,const avxpos4_g2_jac1 *in);
void avxpos4_r52_g2_jac1_psi(avxpos4_g2_jac1 *out,const avxpos4_g2_jac1 *in);
#endif
