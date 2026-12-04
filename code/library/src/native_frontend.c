#include "native_frontend.h"
#include "native_transport.h"
#include "decompress8_internal.h"
#include "decompress4_internal.h"
#include "decompress2_internal.h"
#include "avxpos4_subgroup8.h"
#include "avxpos4_subgroup4.h"
#include "avxpos4_subgroup2.h"
#include "avxpos4_subgroup1.h"
#include "pmul8_internal.h"
#include "pmul4_internal.h"
#include "pmul2_internal.h"
#include "pmul1_internal.h"
#include "weighted_sum8_internal.h"
#include "frontend1_compat.h"
#include <string.h>
typedef union {
    avxpos4_g1_jac8 p8;avxpos4_g1_jac4 p4;
    avxpos4_g1_jac2 p2;avxpos4_g1_jac1 p1;
} g1_native;
typedef union {
    avxpos4_g2_jac8 p8;avxpos4_g2_jac4 p4;
    avxpos4_g2_jac2 p2;avxpos4_g2_jac1 p1;
} g2_native;
static unsigned nonzero(const uint64_t *p,unsigned n)
{ uint64_t v=0;for (unsigned i=0;i<n;++i) v|=p[i];return v!=0; }
static const avxpos4_point1_kernel *shape1(unsigned g)
{ return avxpos4_point1_select(g,"jacobian","add"); }
static uint64_t decode(g2_native *p,uint8_t *finite,const uint8_t *sig,size_t n)
{
    if (n>=5) return avxpos4_r52_g2_uncompress8(&p->p8,finite,sig,n);
    if (n>=3) return avxpos4_r52_g2_uncompress4(&p->p4,finite,sig,n);
    if (n==2) return avxpos4_r52_g2_uncompress2(&p->p2,finite,sig,n);
    blst_p2_affine a;blst_p2 j;
    if (blst_p2_uncompress(&a,sig)!=BLST_SUCCESS) return 0;
    blst_p2_from_affine(&j,&a);*finite=(uint8_t)nonzero((const uint64_t *)&a.x,12);
    if (!*finite) memset(&j.z,0,sizeof(j.z));
    avxpos4_point1_from_mont384((uint64_t *)&p->p1,(const uint64_t *)&j,shape1(2));return 1;
}
static uint8_t g2_subgroup(const g2_native *p,size_t n)
{
    if (n>=5) return avxpos4_r52_g2_jac8_subgroup(&p->p8);
    if (n>=3) return avxpos4_r52_g2_jac4_subgroup(&p->p4);
    if (n==2) return avxpos4_r52_g2_jac2_subgroup(&p->p2);
    return avxpos4_r52_g2_jac1_subgroup(&p->p1);
}
static uint8_t import_pk(g1_native *p,const blst_p1_affine *pk,size_t n)
{
    blst_p1_affine padded[8]={0};memcpy(padded,pk,n*sizeof(*pk));uint8_t finite=0;
    for (unsigned l=0;l<n;++l)
        finite|=(uint8_t)(nonzero((const uint64_t *)(pk+l),12)<<l);
    if (n>=5) avxpos4_pmul8_pack((uint64_t *)&p->p8,padded,1);
    else if (n>=3) avxpos4_pmul4_pack((uint64_t *)&p->p4,padded,1);
    else if (n==2) avxpos4_pmul2_pack((uint64_t *)&p->p2,padded,1);
    else {
        blst_p1 j;blst_p1_from_affine(&j,pk);
        if (!nonzero(pk->x.l,6)) memset(&j.z,0,sizeof(j.z));
        avxpos4_point1_from_mont384((uint64_t *)&p->p1,(const uint64_t *)&j,shape1(1));
        /* The genuine singleton legacy predicate accepts this sentinel. */
        finite=1;
    }
    return finite;
}
static uint8_t g1_subgroup(const g1_native *p,size_t n)
{
    if (n>=5) return avxpos4_r52_g1_jac8_subgroup(&p->p8);
    if (n>=3) return avxpos4_r52_g1_jac4_subgroup(&p->p4);
    if (n==2) return avxpos4_r52_g1_jac2_subgroup(&p->p2);
    return avxpos4_r52_g1_jac1_subgroup(&p->p1);
}
static void g1_products(blst_p1 out[8],g1_native *p,const uint8_t *const s[8],size_t n)
{
    if (n>=5) {
        avxpos4_r52_g1_pmul8(&p->p8,&p->p8,s,64);
        avxpos4_pmul8_unpack(out,(const uint64_t *)&p->p8,1);
    } else if (n>=3) {
        avxpos4_r52_g1_pmul4(&p->p4,&p->p4,s,64);
        avxpos4_point4_to_mont384((uint64_t *)out,(const uint64_t *)&p->p4,avxpos4_point4_select(1,"jacobian","add"));
    } else if (n==2) {
        /* Preserve the selected boundary scan, independently of native's
         * register-scan policy. This experiment changes transport only. */
        avxpos4_r52_g1_pmul2_mode(&p->p2,&p->p2,s,64,AVXPOS4_PMUL2_G1_WINDOW64,AVXPOS4_PMUL2_G1_BOUNDARY_SCAN);
        avxpos4_point2_to_mont384((uint64_t *)out,(const uint64_t *)&p->p2,avxpos4_point2_select(1,"jacobian","add"));
    } else {
        avxpos4_r52_g1_pmul1_mode(&p->p1,&p->p1,s[0],64,AVXPOS4_PMUL1_G1_BOUNDARY_WINDOW64,AVXPOS4_PMUL1_G1_BOUNDARY_SCAN);
        avxpos4_point1_to_mont384((uint64_t *)out,(const uint64_t *)&p->p1,shape1(1));
    }
}
static void sum2(avxpos4_g2_jac1 *out,avxpos4_g2_jac2 *p,const uint8_t *const s[2])
{
    avxpos4_r52_g2_pmul2_mode(p,p,s,64,AVXPOS4_PMUL2_G2_WINDOW64,AVXPOS4_PMUL2_G2_BOUNDARY_SCAN);
    avxpos4_r52_g2_sum2(p,p);avxpos4_g2_2_to_1(out,p,0);
}
static void sum4(avxpos4_g2_jac1 *out,avxpos4_g2_jac4 *p,const uint8_t *const s[4])
{
    avxpos4_r52_g2_pmul4(p,p,s,64);avxpos4_r52_g2_sum4(p,p);avxpos4_g2_4_to_1(out,p,0);
}
static void g2_weighted_sum(blst_p2 *out,g2_native *p,const uint8_t *const s[8],size_t n,unsigned native_sum8)
{
    avxpos4_g2_jac1 sum;
    if (n>=7) {
        avxpos4_r52_g2_pmul8(&p->p8,&p->p8,s,64);
        if (!native_sum8) {
            blst_p2 products[8];avxpos4_pmul8_unpack(products,(const uint64_t *)&p->p8,2);
            *out=products[0];for (unsigned l=1;l<n;++l) blst_p2_add_or_double(out,out,products+l,NULL);
            return;
        }
        avxpos4_r52_g2_sum8(&sum,&p->p8);
    } else if (n>=5) {
        avxpos4_g2_jac4 first;avxpos4_g2_jac1 tail;
        avxpos4_g2_8_to_4(&first,&p->p8,0);sum4(&sum,&first,s);
        if (n==6) {
            avxpos4_g2_jac4 rest;avxpos4_g2_jac2 pair;
            avxpos4_g2_8_to_4(&rest,&p->p8,4);avxpos4_g2_4_to_2(&pair,&rest,0);sum2(&tail,&pair,s+4);
        } else {
            avxpos4_g2_8_to_1(&tail,&p->p8,4);
            blst_p2 point;
            avxpos4_point1_to_mont384((uint64_t *)&point,(const uint64_t *)&tail,shape1(2));
            (void)avxpos4_p2_pmul1_mont384(&point,&point,s[4],64);
            avxpos4_point1_from_mont384((uint64_t *)&tail,(const uint64_t *)&point,shape1(2));
        }
        avxpos4_g2_jac1_add(&sum,&sum,&tail);
    } else if (n>=3) sum4(&sum,&p->p4,s);
    else if (n==2) sum2(&sum,&p->p2,s);
    else {
        avxpos4_r52_g2_pmul1_mode(&sum,&p->p1,s[0],64,AVXPOS4_PMUL1_G2_BOUNDARY_WINDOW64,AVXPOS4_PMUL1_G2_BOUNDARY_SCAN);
    }
    avxpos4_point1_to_mont384((uint64_t *)out,(const uint64_t *)&sum,shape1(2));
}
BLST_ERROR avxpos4_vms_native_frontend(blst_p1 *products,blst_p2 *signature_sum,
    const blst_p1_affine *pk,size_t pk_check,const uint8_t *sigs,size_t sig_check,
    const uint8_t *scalars,size_t n,unsigned native_sum8)
{
    if (!products || !signature_sum || !pk || !sigs || !scalars || n==0 || n>8) return BLST_BAD_ENCODING;
    if (n==1) {
        blst_p2_affine signature;blst_p1 product;blst_p2 sum;
        if (blst_p2_uncompress(&signature,sigs)!=BLST_SUCCESS) return BLST_BAD_ENCODING;
        if (sig_check && !avxpos4_p2_affine_groupcheck1_compat(&signature)) return BLST_POINT_NOT_IN_GROUP;
        if (pk_check && !avxpos4_p1_affine_groupcheck1_compat(pk)) return BLST_POINT_NOT_IN_GROUP;
        avxpos4_p2_affine_pmul1_compat(&sum,&signature,scalars,64);
        avxpos4_p1_affine_pmul1_compat(&product,pk,scalars,64);
        *signature_sum=sum;*products=product;return BLST_SUCCESS;
    }
    g2_native sig;g1_native key;uint8_t finite;unsigned wanted=(1u<<n)-1;
    if (!decode(&sig,&finite,sigs,n)) return BLST_BAD_ENCODING;
    if (sig_check && ((finite&g2_subgroup(&sig,n)&wanted)!=wanted)) return BLST_POINT_NOT_IN_GROUP;
    finite=import_pk(&key,pk,n);
    if (pk_check && ((finite&g1_subgroup(&key,n)&wanted)!=wanted)) return BLST_POINT_NOT_IN_GROUP;
    const uint8_t *s[8]={0};for (unsigned l=0;l<n;++l) s[l]=scalars+8*l;
    blst_p1 result[8];blst_p2 sum;
    g2_weighted_sum(&sum,&sig,s,n,native_sum8);g1_products(result,&key,s,n);
    *signature_sum=sum;memcpy(products,result,n*sizeof(*products));return BLST_SUCCESS;
}
