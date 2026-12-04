/* Direct native-stage call counters inside the fused production helper. */
#include "../src/native_frontend.h"
#include "../src/native_transport.h"
#include "../src/backend_config.h"
static size_t native_stages[4][STAGES],frontend_calls;
static unsigned in_native_frontend;
BLST_ERROR __real_avxpos4_vms_native_frontend(blst_p1 *,blst_p2 *,const blst_p1_affine *,size_t,const uint8_t *,size_t,const uint8_t *,size_t,unsigned);
BLST_ERROR __wrap_avxpos4_vms_native_frontend(blst_p1 *o,blst_p2 *sum,const blst_p1_affine *p,size_t pc,const uint8_t *sig,size_t sc,const uint8_t *r,size_t n,unsigned m)
{ ++frontend_calls;++in_native_frontend;BLST_ERROR e=__real_avxpos4_vms_native_frontend(o,sum,p,pc,sig,sc,r,n,m);--in_native_frontend;return e; }
uint8_t __real_avxpos4_r52_g1_jac1_subgroup(const avxpos4_g1_jac1 *p);
uint8_t __wrap_avxpos4_r52_g1_jac1_subgroup(const avxpos4_g1_jac1 *p)
{ if (in_native_frontend) ++native_stages[0][S1];return __real_avxpos4_r52_g1_jac1_subgroup(p); }
int __real_avxpos4_r52_g1_pmul1_mode(avxpos4_g1_jac1 *o,const avxpos4_g1_jac1 *p,const uint8_t *s,size_t b,unsigned w,unsigned m);
int __wrap_avxpos4_r52_g1_pmul1_mode(avxpos4_g1_jac1 *o,const avxpos4_g1_jac1 *p,const uint8_t *s,size_t b,unsigned w,unsigned m)
{ if (in_native_frontend) ++native_stages[0][P1];return __real_avxpos4_r52_g1_pmul1_mode(o,p,s,b,w,m); }
uint8_t __real_avxpos4_r52_g2_jac1_subgroup(const avxpos4_g2_jac1 *p);
uint8_t __wrap_avxpos4_r52_g2_jac1_subgroup(const avxpos4_g2_jac1 *p)
{ if (in_native_frontend) ++native_stages[0][S2];return __real_avxpos4_r52_g2_jac1_subgroup(p); }
int __real_avxpos4_r52_g2_pmul1_mode(avxpos4_g2_jac1 *o,const avxpos4_g2_jac1 *p,const uint8_t *s,size_t b,unsigned w,unsigned m);
int __wrap_avxpos4_r52_g2_pmul1_mode(avxpos4_g2_jac1 *o,const avxpos4_g2_jac1 *p,const uint8_t *s,size_t b,unsigned w,unsigned m)
{ if (in_native_frontend) ++native_stages[0][P2];return __real_avxpos4_r52_g2_pmul1_mode(o,p,s,b,w,m); }
uint64_t __real_avxpos4_r52_g2_uncompress2(avxpos4_g2_jac2 *o,uint8_t *f,const uint8_t *s,size_t n);
uint64_t __wrap_avxpos4_r52_g2_uncompress2(avxpos4_g2_jac2 *o,uint8_t *f,const uint8_t *s,size_t n)
{ if (in_native_frontend) ++native_stages[1][D];return __real_avxpos4_r52_g2_uncompress2(o,f,s,n); }
uint8_t __real_avxpos4_r52_g1_jac2_subgroup(const avxpos4_g1_jac2 *p);
uint8_t __wrap_avxpos4_r52_g1_jac2_subgroup(const avxpos4_g1_jac2 *p)
{ if (in_native_frontend) ++native_stages[1][S1];return __real_avxpos4_r52_g1_jac2_subgroup(p); }
int __real_avxpos4_r52_g1_pmul2_mode(avxpos4_g1_jac2 *o,const avxpos4_g1_jac2 *p,const uint8_t *const s[2],size_t b,unsigned w,unsigned m);
int __wrap_avxpos4_r52_g1_pmul2_mode(avxpos4_g1_jac2 *o,const avxpos4_g1_jac2 *p,const uint8_t *const s[2],size_t b,unsigned w,unsigned m)
{ if (in_native_frontend) ++native_stages[1][P1];return __real_avxpos4_r52_g1_pmul2_mode(o,p,s,b,w,m); }
uint8_t __real_avxpos4_r52_g2_jac2_subgroup(const avxpos4_g2_jac2 *p);
uint8_t __wrap_avxpos4_r52_g2_jac2_subgroup(const avxpos4_g2_jac2 *p)
{ if (in_native_frontend) ++native_stages[1][S2];return __real_avxpos4_r52_g2_jac2_subgroup(p); }
int __real_avxpos4_r52_g2_pmul2_mode(avxpos4_g2_jac2 *o,const avxpos4_g2_jac2 *p,const uint8_t *const s[2],size_t b,unsigned w,unsigned m);
int __wrap_avxpos4_r52_g2_pmul2_mode(avxpos4_g2_jac2 *o,const avxpos4_g2_jac2 *p,const uint8_t *const s[2],size_t b,unsigned w,unsigned m)
{ if (in_native_frontend) ++native_stages[1][P2];return __real_avxpos4_r52_g2_pmul2_mode(o,p,s,b,w,m); }
void __real_avxpos4_r52_g2_sum2(avxpos4_g2_jac2 *o,const avxpos4_g2_jac2 *p);
void __wrap_avxpos4_r52_g2_sum2(avxpos4_g2_jac2 *o,const avxpos4_g2_jac2 *p)
{ if (in_native_frontend) ++native_stages[1][SUM];return __real_avxpos4_r52_g2_sum2(o,p); }
uint64_t __real_avxpos4_r52_g2_uncompress4(avxpos4_g2_jac4 *o,uint8_t *f,const uint8_t *s,size_t n);
uint64_t __wrap_avxpos4_r52_g2_uncompress4(avxpos4_g2_jac4 *o,uint8_t *f,const uint8_t *s,size_t n)
{ if (in_native_frontend) ++native_stages[2][D];return __real_avxpos4_r52_g2_uncompress4(o,f,s,n); }
uint8_t __real_avxpos4_r52_g1_jac4_subgroup(const avxpos4_g1_jac4 *p);
uint8_t __wrap_avxpos4_r52_g1_jac4_subgroup(const avxpos4_g1_jac4 *p)
{ if (in_native_frontend) ++native_stages[2][S1];return __real_avxpos4_r52_g1_jac4_subgroup(p); }
int __real_avxpos4_r52_g1_pmul4(avxpos4_g1_jac4 *o,const avxpos4_g1_jac4 *p,const uint8_t *const s[4],size_t b);
int __wrap_avxpos4_r52_g1_pmul4(avxpos4_g1_jac4 *o,const avxpos4_g1_jac4 *p,const uint8_t *const s[4],size_t b)
{ if (in_native_frontend) ++native_stages[2][P1];return __real_avxpos4_r52_g1_pmul4(o,p,s,b); }
uint8_t __real_avxpos4_r52_g2_jac4_subgroup(const avxpos4_g2_jac4 *p);
uint8_t __wrap_avxpos4_r52_g2_jac4_subgroup(const avxpos4_g2_jac4 *p)
{ if (in_native_frontend) ++native_stages[2][S2];return __real_avxpos4_r52_g2_jac4_subgroup(p); }
int __real_avxpos4_r52_g2_pmul4(avxpos4_g2_jac4 *o,const avxpos4_g2_jac4 *p,const uint8_t *const s[4],size_t b);
int __wrap_avxpos4_r52_g2_pmul4(avxpos4_g2_jac4 *o,const avxpos4_g2_jac4 *p,const uint8_t *const s[4],size_t b)
{ if (in_native_frontend) ++native_stages[2][P2];return __real_avxpos4_r52_g2_pmul4(o,p,s,b); }
void __real_avxpos4_r52_g2_sum4(avxpos4_g2_jac4 *o,const avxpos4_g2_jac4 *p);
void __wrap_avxpos4_r52_g2_sum4(avxpos4_g2_jac4 *o,const avxpos4_g2_jac4 *p)
{ if (in_native_frontend) ++native_stages[2][SUM];return __real_avxpos4_r52_g2_sum4(o,p); }
uint64_t __real_avxpos4_r52_g2_uncompress8(avxpos4_g2_jac8 *o,uint8_t *f,const uint8_t *s,size_t n);
uint64_t __wrap_avxpos4_r52_g2_uncompress8(avxpos4_g2_jac8 *o,uint8_t *f,const uint8_t *s,size_t n)
{ if (in_native_frontend) ++native_stages[3][D];return __real_avxpos4_r52_g2_uncompress8(o,f,s,n); }
uint8_t __real_avxpos4_r52_g1_jac8_subgroup(const avxpos4_g1_jac8 *p);
uint8_t __wrap_avxpos4_r52_g1_jac8_subgroup(const avxpos4_g1_jac8 *p)
{ if (in_native_frontend) ++native_stages[3][S1];return __real_avxpos4_r52_g1_jac8_subgroup(p); }
int __real_avxpos4_r52_g1_pmul8(avxpos4_g1_jac8 *o,const avxpos4_g1_jac8 *p,const uint8_t *const s[8],size_t b);
int __wrap_avxpos4_r52_g1_pmul8(avxpos4_g1_jac8 *o,const avxpos4_g1_jac8 *p,const uint8_t *const s[8],size_t b)
{ if (in_native_frontend) ++native_stages[3][P1];return __real_avxpos4_r52_g1_pmul8(o,p,s,b); }
uint8_t __real_avxpos4_r52_g2_jac8_subgroup(const avxpos4_g2_jac8 *p);
uint8_t __wrap_avxpos4_r52_g2_jac8_subgroup(const avxpos4_g2_jac8 *p)
{ if (in_native_frontend) ++native_stages[3][S2];return __real_avxpos4_r52_g2_jac8_subgroup(p); }
int __real_avxpos4_r52_g2_pmul8(avxpos4_g2_jac8 *o,const avxpos4_g2_jac8 *p,const uint8_t *const s[8],size_t b);
int __wrap_avxpos4_r52_g2_pmul8(avxpos4_g2_jac8 *o,const avxpos4_g2_jac8 *p,const uint8_t *const s[8],size_t b)
{ if (in_native_frontend) ++native_stages[3][P2];return __real_avxpos4_r52_g2_pmul8(o,p,s,b); }
void __real_avxpos4_r52_g2_sum8(avxpos4_g2_jac1 *o,const avxpos4_g2_jac8 *p);
void __wrap_avxpos4_r52_g2_sum8(avxpos4_g2_jac1 *o,const avxpos4_g2_jac8 *p)
{ if (in_native_frontend) ++native_stages[3][SUM];return __real_avxpos4_r52_g2_sum8(o,p); }
int __real_avxpos4_p2_affine_pmul_sum8(blst_p2 *o,const blst_p2_affine p[8],const uint8_t *const s[8],size_t b);
int __wrap_avxpos4_p2_affine_pmul_sum8(blst_p2 *o,const blst_p2_affine p[8],const uint8_t *const s[8],size_t b)
{ ++stages[2][SUM];return __real_avxpos4_p2_affine_pmul_sum8(o,p,s,b); }
