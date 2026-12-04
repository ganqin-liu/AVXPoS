#include "pmul4_oracle.h"
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"FAIL weighted_sum4 line %d: %s\n",__LINE__,#x);exit(1); } } while (0)
static unsigned checks;
void avxpos4_p2_sum4_reference(blst_p2 *,const blst_p2 [4]);
void avxpos4_p2_add_reference(blst_p2 *,const blst_p2 *);
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    blst_p2 p=*blst_p2_generator(),negative=p,old,reference;
    blst_p2_cneg(&negative,1);old=p;
    avxpos4_p2_add_reference(&old,&negative);
    blst_p2_add_or_double(&reference,&p,&negative,NULL);
    REQUIRE(blst_p2_is_inf(&reference));REQUIRE(!blst_p2_is_equal(&old,&reference));
    printf("R48 G2 counterexample G+(-G): is_inf=%d on_curve=%d; BLST is_inf=1\n",blst_p2_is_inf(&old),blst_p2_on_curve(&old));
    blst_p2 cancel[4]={p,negative,p,negative};avxpos4_p2_sum4_reference(&old,cancel);
    REQUIRE(!blst_p2_is_equal(&old,&reference));
    printf("R48 G2 counterexample four-point sum: is_inf=%d on_curve=%d; BLST is_inf=1\n",blst_p2_is_inf(&old),blst_p2_on_curve(&old));
    const unsigned bits_cases[]={0,1,63,64,65,255,256,512};
    const avxpos4_point4_kernel *k=avxpos4_point4_select(2,"jacobian","add");
    for (unsigned batch=0;batch<48;++batch) {
        p8_oracle p[4],want[4],got[4];blst_p2_affine affine[4];
        uint8_t bytes[4][64];const uint8_t *scalars[4];
        for (unsigned lane=0;lane<4;++lane) {
            p8_seed(p+lane,2,773+batch*17+lane,batch%3==0);
            for (unsigned j=0;j<64;++j) bytes[lane][j]=(uint8_t)(batch*11+lane*19+j*31);
            scalars[lane]=bytes[lane];
        }
        switch (batch%8) {
        case 0: memset(p,0,sizeof(p));break;
        case 1: for (unsigned lane=1;lane<4;++lane) p[lane]=p[0];break;
        case 2: p[1]=p[0];p8_negate(p+1,2);p[3]=p[2];p8_negate(p+3,2);
                memcpy(bytes[1],bytes[0],64);memcpy(bytes[3],bytes[2],64);break;
        case 3: memset(bytes,0,sizeof(bytes));break;
        case 4: sg8_torsion(p+0,2,13);sg8_torsion(p+1,2,23);break;
        case 5: memset(p+0,0,sizeof(p[0]));memset(p+3,0,sizeof(p[3]));break;
        case 6: scalars[1]=NULL;break;
        default: break;
        }
        blst_p2 sum={0},actual;
        for (unsigned lane=0;lane<4;++lane) {
            blst_p2_to_affine(affine+lane,&p[lane].p2);
            blst_p2_add_or_double(&sum,&sum,&p[lane].p2,NULL);
        }
        avxpos4_g2_jac4 packed,out;
        p4_pack((uint64_t *)&packed,p,k,19+batch+(batch&1?0x10000:0));
        avxpos4_r52_g2_sum4(&out,&packed);REQUIRE(p4_range((const uint64_t *)&out,k));
        p4_unpack(got,(const uint64_t *)&out,k);
        for (unsigned lane=0;lane<4;++lane) { REQUIRE(blst_p2_is_equal(&got[lane].p2,&sum));++checks; }
        avxpos4_r52_g2_sum4(&packed,&packed);p4_unpack(got,(const uint64_t *)&packed,k);
        for (unsigned lane=0;lane<4;++lane) { REQUIRE(blst_p2_is_equal(&got[lane].p2,&sum));++checks; }
        for (unsigned b=0;b<sizeof(bits_cases)/sizeof(bits_cases[0]);++b) {
            unsigned bits=bits_cases[b];memset(&sum,0,sizeof(sum));
            for (unsigned lane=0;lane<4;++lane) {
                if (bits) pm8_slow(want+lane,p+lane,2,scalars[lane],bits);else want[lane]=p[lane];
                blst_p2_add_or_double(&sum,&sum,&want[lane].p2,NULL);
            }
            REQUIRE(!avxpos4_p2_affine_pmul_sum4(&actual,affine,scalars,bits));
            REQUIRE(blst_p2_is_equal(&actual,&sum));++checks;
            for (unsigned w=3;w<=6;++w) for (unsigned scan=0;scan<2;++scan) {
                REQUIRE(!avxpos4_p2_affine_pmul_sum4_mode(&actual,affine,scalars,bits,w,scan));
                REQUIRE(blst_p2_is_equal(&actual,&sum));++checks;
            }
        }
        unsigned char before[sizeof(actual)];memcpy(before,&actual,sizeof(actual));
        REQUIRE(avxpos4_p2_affine_pmul_sum4(&actual,affine,scalars,513)==-1 && !memcmp(before,&actual,sizeof(actual)));
        REQUIRE(avxpos4_p2_affine_pmul_sum4(&actual,NULL,scalars,64)==-1 && !memcmp(before,&actual,sizeof(actual)));
        REQUIRE(avxpos4_p2_affine_pmul_sum4(NULL,affine,scalars,64)==-1);
    }
    printf("PASS weighted_sum4: %u comparisons; complete native four-point reduction and fused affine pmul/sum, full curve/torsion/equal/opposite/infinity/zero/cancellation, both scans and windows 3..6\n",checks);
    return 0;
}
