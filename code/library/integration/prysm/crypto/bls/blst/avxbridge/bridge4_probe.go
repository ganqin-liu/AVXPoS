//go:build linux && amd64 && !blst_disabled && opttest

package avxbridge

/*
#include "bridge4.h"
#include "avxpos4_hash1.h"
#include "../../../../../../src/eprime_internal.h"
#include <string.h>
// Independent ordinary Jacobian doubling with a=240i. This deliberately
// avoids BLST's public point-add function, whose Go ABI fixes a=0.
static void opt_probe_double(blst_p2 *o,const blst_p2 *p) {
    blst_fp2 yy,yyyy,zz,m,s,t,a={0};blst_p2 r;uint64_t w[6]={240};
    blst_fp_from_uint64(&a.fp[1],w);
    blst_fp2_sqr(&yy,&p->y);blst_fp2_sqr(&yyyy,&yy);blst_fp2_sqr(&zz,&p->z);
    blst_fp2_sqr(&m,&p->x);blst_fp2_add(&t,&m,&m);blst_fp2_add(&m,&m,&t);
    blst_fp2_sqr(&t,&zz);blst_fp2_mul(&t,&t,&a);blst_fp2_add(&m,&m,&t);
    blst_fp2_mul(&s,&p->x,&yy);blst_fp2_add(&s,&s,&s);blst_fp2_add(&s,&s,&s);
    blst_fp2_sqr(&r.x,&m);blst_fp2_add(&t,&s,&s);blst_fp2_sub(&r.x,&r.x,&t);
    blst_fp2_sub(&t,&s,&r.x);blst_fp2_mul(&r.y,&m,&t);
    for (unsigned i=0;i<3;++i) blst_fp2_add(&yyyy,&yyyy,&yyyy);
    blst_fp2_sub(&r.y,&r.y,&yyyy);blst_fp2_mul(&r.z,&p->y,&p->z);blst_fp2_add(&r.z,&r.z,&r.z);*o=r;
}
static int opt_probe_eprime(void) {
    for (unsigned trial=0;trial<16;++trial) {
        blst_fp2 u={0},z={0},z2,z3;uint64_t w[6]={trial};
        blst_fp_from_uint64(&u.fp[0],w);w[0]=trial+19;blst_fp_from_uint64(&u.fp[1],w);
        blst_p2 p,q,want,got,inf={0};
        map_to_isogenous_E2((POINTonE23 *)&p,(const limb_t (*)[6])&u);
        opt_probe_double(&want,&p);
        avxpos4_eprime_add_mont384((uint64_t *)&got,(const uint64_t *)&p,(const uint64_t *)&p);
        if (!blst_p2_is_equal(&got,&want)) return 1;
        w[0]=trial+5;blst_fp_from_uint64(&z.fp[0],w);w[0]=trial+7;blst_fp_from_uint64(&z.fp[1],w);
        blst_fp2_sqr(&z2,&z);blst_fp2_mul(&z3,&z2,&z);q=p;
        blst_fp2_mul(&q.x,&q.x,&z2);blst_fp2_mul(&q.y,&q.y,&z3);blst_fp2_mul(&q.z,&q.z,&z);
        avxpos4_eprime_add_mont384((uint64_t *)&got,(const uint64_t *)&p,(const uint64_t *)&q);
        if (!blst_p2_is_equal(&got,&want)) return 2;
        got=p;avxpos4_eprime_add_mont384((uint64_t *)&got,(const uint64_t *)&got,(const uint64_t *)&q);
        if (!blst_p2_is_equal(&got,&want)) return 3;
        got=q;avxpos4_eprime_add_mont384((uint64_t *)&got,(const uint64_t *)&p,(const uint64_t *)&got);
        if (!blst_p2_is_equal(&got,&want)) return 4;
        q=p;blst_p2_cneg(&q,1);avxpos4_eprime_add_mont384((uint64_t *)&got,(const uint64_t *)&p,(const uint64_t *)&q);
        if (!blst_p2_is_inf(&got)) return 5;
        avxpos4_eprime_add_mont384((uint64_t *)&got,(const uint64_t *)&p,(const uint64_t *)&inf);
        if (!blst_p2_is_equal(&got,&p)) return 6;
        avxpos4_eprime_add_mont384((uint64_t *)&got,(const uint64_t *)&inf,(const uint64_t *)&p);
        if (!blst_p2_is_equal(&got,&p)) return 7;
    }
    unsigned char msg[300],dst[300],aug[37];
    for (unsigned i=0;i<300;++i) { msg[i]=(unsigned char)i;dst[i]=(unsigned char)(i*7); }
    memset(aug,0x69,sizeof(aug));
    const size_t lengths[]={0,1,31,32,33,64,255,256,300};
    for (unsigned i=0;i<9;++i) {
        blst_p2 a,b;size_t n=lengths[i],dn=lengths[8-i];
        avxpos4_hash_to_g2_1x(&a,msg,n,dst,dn,aug,sizeof(aug));
        blst_hash_to_g2(&b,msg,n,dst,dn,aug,sizeof(aug));
        if (!blst_p2_is_equal(&a,&b)) return 8;
    }
    return 0;
}
*/
import "C"

// Test-only hooks. The normal build has no atomic tracing in native calls.
func OptResetTrace()            { C.opt_trace_reset() }
func OptTrace(slot int) uint64  { return uint64(C.opt_trace_get(C.uint(slot))) }
func OptFailNextAccumulator()   { C.opt_test_fail_next_accumulator() }
func OptLiveAccumulators() uint { return uint(C.opt_test_live_accumulators()) }
func OptProbeEprime() int {
	if !Available() {
		return -1
	}
	return int(C.opt_probe_eprime())
}
