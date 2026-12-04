#include "point1_oracle.h"
#include <inttypes.h>

static uint64_t checks;
static void apply(uint64_t *out,const uint64_t *a,const uint64_t *b,unsigned g,unsigned op)
{
    if (g==1) {
        if (op==2) avxpos4_g1_jac1_double((avxpos4_g1_jac1 *)out,(const avxpos4_g1_jac1 *)a);
        else if (op==1) avxpos4_g1_jac1_add_unequal((avxpos4_g1_jac1 *)out,(const avxpos4_g1_jac1 *)a,(const avxpos4_g1_jac1 *)b);
        else avxpos4_g1_jac1_add((avxpos4_g1_jac1 *)out,(const avxpos4_g1_jac1 *)a,(const avxpos4_g1_jac1 *)b);
    } else {
        if (op==2) avxpos4_g2_jac1_double((avxpos4_g2_jac1 *)out,(const avxpos4_g2_jac1 *)a);
        else if (op==1) avxpos4_g2_jac1_add_unequal((avxpos4_g2_jac1 *)out,(const avxpos4_g2_jac1 *)a,(const avxpos4_g2_jac1 *)b);
        else avxpos4_g2_jac1_add((avxpos4_g2_jac1 *)out,(const avxpos4_g2_jac1 *)a,(const avxpos4_g2_jac1 *)b);
    }
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    for (unsigned g=1;g<=2;++g) {
        const avxpos4_point1_kernel *k=avxpos4_point1_select(g,"jacobian","add");
        const avxpos4_point1_kernel *d=avxpos4_point1_select(g,"jacobian","double");
        const avxpos4_point1_kernel *u=avxpos4_point1_select(g,"jacobian","add_unequal");
        if (!k||!d||!u||k->layout!=d->layout||k->layout!=u->layout||k->words!=32*g||k->words!=d->words||k->words!=u->words) abort();
        p8_oracle p,q,actual;p8_seed(&p,g,937,1);p8_seed(&q,g,725,1);
        _Alignas(64) uint64_t a[66],b[66];
        a[0]=a[k->words+1]=b[0]=b[k->words+1]=UINT64_C(0x56789abc4321fed0);
        p1_pack(a+1,&p,k,0x10001);
        for (unsigned step=0;step<160;++step) {
            unsigned op=step%3;
            if (step%16==0) {
                if (step) { p8_seed(&p,g,937+step,1);p1_pack(a+1,&p,k,0x10001+step); }
                q=p;p8_negate(&q,g);
            }
            if (step%16==4) q=p;
            if (step%16==8) memset(&q,0,sizeof(q));
            if (step%16==12) { memset(&p,0,sizeof(p));p1_pack(a+1,&p,k,0x10001); }
            if (op==1&&!p8_inf(&p,g)&&!p8_inf(&q,g)&&p8_equal(&p,&q,g)) p8_negate(&q,g);
            p1_pack(b+1,&q,k,17+step);
            uint64_t *dst=step%2?b+1:a+1;
            apply(dst,a+1,b+1,g,op);
            if (op==2) p8_double(&p,&p,g);else p8_add(&p,&p,&q,g);
            if (!p1_range(dst,k)||!p1_unpack(&actual,dst,k)||!p8_on_curve(&actual,g)||!p8_equal(&actual,&p,g)) abort();
            if (a[0]!=UINT64_C(0x56789abc4321fed0)||b[0]!=a[0]||a[k->words+1]!=a[0]||b[k->words+1]!=a[0]) abort();
            ++checks;
            if (dst!=a+1) memcpy(a+1,dst,k->words*sizeof(uint64_t));
        }
        p8_seed(&p,g,6391,1);p1_pack(a+1,&p,k,0x10001);
        for (unsigned step=0;step<16;++step) {
            apply(a+1,a+1,a+1,g,0);p8_double(&p,&p,g);
            if (!p1_range(a+1,k)||!p1_unpack(&actual,a+1,k)||!p8_equal(&actual,&p,g)) abort();
            ++checks;
        }
        printf("PASS selected G%u single-point mixed API chain\n",g);
    }
    if (avxpos4_point1_select(0,"jacobian","add")||avxpos4_point1_select(3,"jacobian","add")||
        avxpos4_point1_select(1,NULL,"add")||avxpos4_point1_select(1,"jacobian",NULL)||
        avxpos4_point1_select(1,"homogeneous","add")||avxpos4_point1_select(1,"jacobian","bad")) abort();
    printf("PASS point1 selected API: six typed entry points; %" PRIu64 " BLST point checks; mixed four/two-operation chains and aliases\n",checks);
    return 0;
}
