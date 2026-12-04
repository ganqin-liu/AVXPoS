/* Text inserted by gen_vms8_route.py into the actual G2 signature stage. */
#if defined(AVXPOS4_VMS_NEW_FRONTEND4) && AVXPOS4_OPT_PMUL_SUM4
    if (ncase >= 3 && ncase <= 6)
    {
        blst_p2_affine padded[4];
        const blst_p2_affine *first = sig;
        if (ncase == 3)
        {
            pad_p2_affines_to_4(padded, sig, ncase);
            fill_scalar_ptrs64_padded(scalar_ptrs, scalars64, ncase, 4);
            first = padded;
        }
        (void)avxpos4_p2_affine_pmul_sum4((blst_p2 *)&sum, first, scalar_ptrs, 64);
        if (ncase == 6)
            scalar_mul_p2_affine_batch2_to_jacobian(sig_jac, sig+4, scalar_ptrs+4, 64);
        else if (ncase == 5)
        {
            blst_p2_from_affine_local(sig_jac, sig+4);
            scalar_mul_p2_single((POINTonE23 *)sig_jac, (const POINTonE23 *)sig_jac, scalars64+32, 64);
        }
        for (i = 4; i < ncase; ++i)
            p2_add_assign_dadd(&sum, (const POINTonE23 *)(sig_jac+i-4));
        S = &c->AggrSign.e2;
        if (c->ctrl & AGGR_SIGN_SET)
            p2_add_assign_dadd(S, &sum);
        else
        {
            c->ctrl |= AGGR_SIGN_SET;
            vec_copy(S, &sum, sizeof(*S));
        }
        return BLST_SUCCESS;
    }
#endif
