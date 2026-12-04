#ifndef AVXPOS4_SUBGROUP8_INTERNAL_H
#define AVXPOS4_SUBGROUP8_INTERNAL_H
#include "avxpos4_subgroup8.h"
/* Testable fixed chain, on all curve points; exact out==in supported. */
void avxpos4_r52_g1_jac8_mul_abs_x(avxpos4_g1_jac8 *out,const avxpos4_g1_jac8 *in);
void avxpos4_r52_g2_jac8_mul_abs_x(avxpos4_g2_jac8 *out,const avxpos4_g2_jac8 *in);
/* Twist Frobenius endomorphism; same domain and alias contract. */
void avxpos4_r52_g2_jac8_psi(avxpos4_g2_jac8 *out,const avxpos4_g2_jac8 *in);
#endif
