#include "point2_oracle.h"
#include <inttypes.h>

static uint64_t checks;
static void apply(uint64_t *o,const uint64_t *a,const uint64_t *b,unsigned group,int jac,unsigned op)
{
    if (group==1 && jac) {
        if (op==2) avxpos4_g1_jac2_double((avxpos4_g1_jac2 *)o,(const avxpos4_g1_jac2 *)a);
        else if (op==1) avxpos4_g1_jac2_add_unequal((avxpos4_g1_jac2 *)o,(const avxpos4_g1_jac2 *)a,(const avxpos4_g1_jac2 *)b);
        else avxpos4_g1_jac2_add((avxpos4_g1_jac2 *)o,(const avxpos4_g1_jac2 *)a,(const avxpos4_g1_jac2 *)b);
    } else if (group==2 && jac) {
        if (op==2) avxpos4_g2_jac2_double((avxpos4_g2_jac2 *)o,(const avxpos4_g2_jac2 *)a);
        else if (op==1) avxpos4_g2_jac2_add_unequal((avxpos4_g2_jac2 *)o,(const avxpos4_g2_jac2 *)a,(const avxpos4_g2_jac2 *)b);
        else avxpos4_g2_jac2_add((avxpos4_g2_jac2 *)o,(const avxpos4_g2_jac2 *)a,(const avxpos4_g2_jac2 *)b);
    } else if (group==1) {
        if (op==2) avxpos4_g1_2_double((avxpos4_g1_2 *)o,(const avxpos4_g1_2 *)a);
        else avxpos4_g1_2_add((avxpos4_g1_2 *)o,(const avxpos4_g1_2 *)a,(const avxpos4_g1_2 *)b);
    } else {
        if (op==2) avxpos4_g2_2_double((avxpos4_g2_2 *)o,(const avxpos4_g2_2 *)a);
        else avxpos4_g2_2_add((avxpos4_g2_2 *)o,(const avxpos4_g2_2 *)a,(const avxpos4_g2_2 *)b);
    }
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    for (unsigned group=1;group<=2;++group) for (int jac=0;jac<=1;++jac) {
        const char *coordinates=jac?"jacobian":"homogeneous";
        const avxpos4_point2_kernel *k=avxpos4_point2_select(group,coordinates,"add");
        const avxpos4_point2_kernel *d=avxpos4_point2_select(group,coordinates,"double");
        const avxpos4_point2_kernel *u=avxpos4_point2_select(group,coordinates,"add_unequal");
        if (!k||!d||k->layout!=d->layout||k->words!=d->words||
            (jac&&(!u||u->layout!=k->layout||u->words!=k->words))||(!jac&&u)) abort();
        p8_oracle p[2],q[2],actual[2];
        for (unsigned lane=0;lane<2;++lane) {
            p8_seed(p+lane,group,937+lane,1);p8_seed(q+lane,group,725+lane,1);
        }
        memset(q,0,sizeof(q[0]));q[1]=p[1];
        _Alignas(64) uint64_t a[130],b[130];
        p2_pack(a+1,p,k,0x10001);
        for (unsigned step=0;step<96;++step) {
            unsigned op=step%3;
            if (step%12==0) { q[0]=p[0];p8_negate(q,group); }
            if (step%12==4) { q[1]=p[1]; }
            if (step%12==8) { memset(q,0,sizeof(q[0]));memset(p+1,0,sizeof(p[1]));p2_pack(a+1,p,k,0x10001); }
            if (jac&&op==1) for (unsigned lane=0;lane<2;++lane)
                if (!p8_inf(p+lane,group)&&!p8_inf(q+lane,group)&&p8_equal(p+lane,q+lane,group)) p8_negate(q+lane,group);
            p2_pack(b+1,q,k,17+step);
            uint64_t *dst=step%2?b+1:a+1;
            apply(dst,a+1,b+1,group,jac,op);
            for (unsigned lane=0;lane<2;++lane) {
                if (op==2) p8_double(p+lane,p+lane,group);else p8_add(p+lane,p+lane,q+lane,group);
            }
            if (!p2_range(dst,k)||!p2_unpack(actual,dst,k)) abort();
            for (unsigned lane=0;lane<2;++lane) {
                if (!p8_on_curve(actual+lane,group)||!p8_equal(actual+lane,p+lane,group)) abort();
                ++checks;
            }
            if (dst!=a+1) memcpy(a+1,dst,k->words*sizeof(uint64_t));
        }
        printf("PASS selected G%u %s mixed API chain\n",group,coordinates);
    }
    if (avxpos4_point2_select(0,"jacobian","add")||avxpos4_point2_select(3,"jacobian","add")||
        avxpos4_point2_select(1,NULL,"add")||avxpos4_point2_select(1,"jacobian",NULL)||
        avxpos4_point2_select(1,"bad","add")||avxpos4_point2_select(1,"jacobian","bad")) abort();
    printf("PASS point2 selected API: 10 typed entry points; %" PRIu64 " BLST lane checks; full-curve mixed chains, aliases, pure-imaginary G2 Z\n",checks);
    return 0;
}
