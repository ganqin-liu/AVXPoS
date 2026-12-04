#ifndef AVXPOS4_BACKEND_CONTROLS_H
#define AVXPOS4_BACKEND_CONTROLS_H
#include "avxpos4_vms8.h"
#define DECLARE(M) \
BLST_ERROR avxpos4_control##M##_avxpos4_vms8_accumulate(blst_pairing *,const blst_p1_affine *,size_t,const uint8_t *,size_t,const uint8_t *,const uint8_t *,size_t); \
void avxpos4_control##M##_avxpos4_vms8_commit(blst_pairing *); \
int avxpos4_control##M##_avxpos4_vms8_finalverify(const blst_pairing *);
DECLARE(00)
DECLARE(01)
DECLARE(10)
DECLARE(11)
#undef DECLARE
typedef BLST_ERROR (*backend_accumulate)(blst_pairing *,const blst_p1_affine *,size_t,const uint8_t *,size_t,const uint8_t *,const uint8_t *,size_t);
typedef void (*backend_commit)(blst_pairing *);
typedef int (*backend_finalverify)(const blst_pairing *);
#endif
