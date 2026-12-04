#define _GNU_SOURCE
#include "point1_oracle.h"
#include "subgroup8_fixtures.h"
#include "../src/frontend1_compat.h"
#include "../src/pmul1_internal.h"
#include "../bench/vms8_prefrontend1.h"
#define REQUIRE(c) do { if (!(c)) { fprintf(stderr,"FAIL compat1:%d %s\n",__LINE__,#c);exit(1); } } while (0)
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    unsigned checks=0;
    for (unsigned g=1;g<=2;++g) for (unsigned kind=0;kind<8;++kind) {
        p8_oracle p;p8_seed(&p,g,95731+17*kind,kind&1);
        if (kind==2||kind==3) sg8_torsion(&p,g,g==1?(kind==2?3:11):(kind==2?13:23));
        if (kind==4) memset(&p,0,sizeof(p));
        if (kind==5) { sg8_torsion(&p,g,g==1?3:13);p8_negate(&p,g); }
        union { blst_p1_affine a1;blst_p2_affine a2; } a,copy;
        size_t bytes=g==1?sizeof(a.a1):sizeof(a.a2);
        if (g==1) blst_p1_to_affine(&a.a1,&p.p1);else blst_p2_to_affine(&a.a2,&p.p2);
        memcpy(&copy,&a,bytes);
        uint64_t old=g==1?avxpos4_p1_affine_groupcheck1_reference(&a.a1):avxpos4_p2_affine_groupcheck1_reference(&a.a2);
        uint64_t now=g==1?avxpos4_p1_affine_groupcheck1_compat(&a.a1):avxpos4_p2_affine_groupcheck1_compat(&a.a2);
        REQUIRE(!!old==!!now);++checks;
        if (g==1&&(kind==2||kind==4||kind==5)) {
            REQUIRE(now==1 && avxpos4_p1_affine_groupcheck1(&a.a1)==0);++checks;
        }
        const unsigned bits[]={0,1,63,64};uint8_t scalar[8];
        for (unsigned j=0;j<4;++j) for (unsigned pattern=0;pattern<4;++pattern) {
            memset(scalar,pattern==0?0:pattern==1?255:0xaa,sizeof(scalar));
            const uint8_t *s=pattern==3?NULL:scalar;
            p8_oracle x,y;
            if (g==1) { avxpos4_p1_affine_pmul1_reference(&x.p1,&a.a1,s,bits[j]);avxpos4_p1_affine_pmul1_compat(&y.p1,&a.a1,s,bits[j]); }
            else { avxpos4_p2_affine_pmul1_reference(&x.p2,&a.a2,s,bits[j]);avxpos4_p2_affine_pmul1_compat(&y.p2,&a.a2,s,bits[j]); }
            REQUIRE(p8_equal(&x,&y,g));++checks;
            /* NULL/zero-bit wrapper copies preserve exact original words. */
            if (!s||!bits[j]) REQUIRE(!memcmp(g==1?(void *)&x.p1:(void *)&x.p2,g==1?(void *)&y.p1:(void *)&y.p2,g==1?sizeof(x.p1):sizeof(x.p2)));
        }
        REQUIRE(!memcmp(&copy,&a,bytes));
    }
    printf("PASS frontend1 compatibility: %u strict/legacy comparisons; X-only G1 sentinel, G2 infinity rejection, NULL/zero-bit copies and 64-bit full-curve products\n",checks);
    return 0;
}
