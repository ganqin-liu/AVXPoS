/* Inserted before the four-point fragment; only new two-point routes opt in. */
#if defined(AVXPOS4_VMS_NEW_FRONTEND2) && AVXPOS4_OPT_PMUL_SUM2
    if (ncase == 2 || ncase == 6)
    {
        if (ncase == 2)
            (void)avxpos4_p2_affine_pmul_sum2((blst_p2 *)&sum,sig,scalar_ptrs,64);
        else
        {
            blst_p2 tail;
#if AVXPOS4_OPT_PMUL_SUM4
            (void)avxpos4_p2_affine_pmul_sum4((blst_p2 *)&sum,sig,scalar_ptrs,64);
#else
            scalar_mul_p2_affine_batch4_to_jacobian(sig_jac,sig,scalar_ptrs,64);
            p2_sum_jacobian_dadd(&sum,(const POINTonE23 *)sig_jac,4);
#endif
            (void)avxpos4_p2_affine_pmul_sum2(&tail,sig+4,scalar_ptrs+4,64);
            p2_add_assign_dadd(&sum,(const POINTonE23 *)&tail);
        }
        S = &c->AggrSign.e2;
        if (c->ctrl & AGGR_SIGN_SET)
            p2_add_assign_dadd(S,&sum);
        else
        {
            c->ctrl |= AGGR_SIGN_SET;
            vec_copy(S,&sum,sizeof(*S));
        }
        return BLST_SUCCESS;
    }
#endif
