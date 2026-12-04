#include "artifact_point8.h"
#include "batch_avx.h"
_Static_assert(sizeof(pointe1_8x)==192*sizeof(uint64_t),"R48 G1 layout");
_Static_assert(sizeof(pointe2_8x)==384*sizeof(uint64_t),"R48 G2 layout");
#define WRAPPERS(g) \
void artifact_g##g##_add(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ pointe##g##_v8x_add((pointe##g##_8x *)out,(const pointe##g##_8x *)a,(const pointe##g##_8x *)b); } \
void artifact_g##g##_double(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ (void)b;pointe##g##_v8x_double((pointe##g##_8x *)out,(const pointe##g##_8x *)a); } \
void artifact_g##g##_dadd(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ pointe##g##_v8x_dadd((pointe##g##_8x *)out,(const pointe##g##_8x *)a,(const pointe##g##_8x *)b); }
WRAPPERS(1)
WRAPPERS(2)
