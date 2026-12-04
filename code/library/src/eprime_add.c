/* Uses the pinned Apache-2.0 BLST complete formula, in our own namespace.
 * Only field-assembly symbols are shared with the host BLST library. */
#include "eprime_internal.h"
#include "fields.h"
#include "bytes.h"
#include "ec_ops.h"
#include <string.h>
typedef struct { vec384x X,Y,Z; } avxpos4_eprime_point;
static void avxpos4_eprime_point_dadd(avxpos4_eprime_point *,
    const avxpos4_eprime_point *,const avxpos4_eprime_point *,const vec384x);
POINT_DADD_IMPL(avxpos4_eprime_point,384x,fp2)
/* A'=240i, not 4*A'. The pinned macro multiplies this by Z^4. */
static const vec384x aprime={
    {0},
    {UINT64_C(0xe53a000003135242),UINT64_C(0x01080c0fdef80285),
     UINT64_C(0xe7889edbe340f6bd),UINT64_C(0x0b51375126310601),
     UINT64_C(0x02d6985717c744ab),UINT64_C(0x1220b4e979ea5467)}
};
void avxpos4_eprime_add_mont384(uint64_t out[36],const uint64_t a[36],const uint64_t b[36])
{
    avxpos4_eprime_point p,q,r;
    memcpy(&p,a,sizeof(p));memcpy(&q,b,sizeof(q));
    avxpos4_eprime_point_dadd(&r,&p,&q,aprime);memcpy(out,&r,sizeof(r));
}
