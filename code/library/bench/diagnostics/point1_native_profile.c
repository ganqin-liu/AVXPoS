/* Native-only long-running loop for statistical cycle sampling. */
#define main point1_historical_main
#include "../bench_point1.c"
#undef main

__attribute__((noinline))
static void profile_native_loop(const avxpos4_point1_kernel *k,uint64_t *state,
                                const uint64_t *b,unsigned calls)
{
    for (unsigned i=0;i<calls;++i) k->run(state,state,b);
}

int main(int argc,char **argv)
{
    if (argc!=5) return 2;
    unsigned g=(unsigned)strtoul(argv[1],NULL,10),calls=(unsigned)strtoul(argv[4],NULL,10);
    int old=!strcmp(argv[2],"old"),dbl=!strcmp(argv[3],"double");
    if ((g!=1&&g!=2)||(!old&&strcmp(argv[2],"current"))||(!dbl&&strcmp(argv[3],"add"))||!calls||calls>10000000) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(1,&cpus);
    if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    const avxpos4_point1_kernel *k=old?old_kernels+3*(g-1)+(dbl?1:0):avxpos4_point1_select(g,"jacobian",argv[3]);
    mpz_t scalar,order;mpz_inits(scalar,order,NULL);
    mpz_set_str(order,"73eda753299d7d483339d80809a1d80553bda402fffe5bfeffffffff00000001",16);
    p8_oracle a[1],b[1],want[1];
    mpz_set_ui(scalar,1000);scalar_point(a,scalar,g);
    mpz_set_ui(scalar,17);scalar_point(b,scalar,g);
    if (dbl) {
        mpz_set_ui(scalar,2);mpz_powm_ui(scalar,scalar,calls,order);
        mpz_mul_ui(scalar,scalar,1000);mpz_mod(scalar,scalar,order);
    } else {
        /* Scalar 1000+17*i is never 0 or 17 in this bounded trajectory. */
        mpz_set_ui(scalar,calls);mpz_mul_ui(scalar,scalar,17);mpz_add_ui(scalar,scalar,1000);
    }
    scalar_point(want,scalar,g);
    uint64_t ra[72],rb[72];_Alignas(64) uint64_t state[192],native_b[192];
    p1_raw(ra,a,k,11);p1_raw(rb,b,k,79);from_raw(state,ra,k);from_raw(native_b,rb,k);
    profile_native_loop(k,state,dbl?NULL:native_b,calls);
    check_native(state,want,k);sink^=state[0];
    mpz_clears(scalar,order,NULL);
    fprintf(stderr,"PASS native profile G%u %s %s %u calls; final BLST/scalar check; sink=%" PRIu64 "\n",g,argv[2],argv[3],calls,sink);
    return 0;
}
