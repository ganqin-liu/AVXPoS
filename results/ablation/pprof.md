## B:opt-n1: CPU profile buckets (ops=30736, sampled CPU=24.03s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 12.320 | 51.3% | 400.8 |
| C final verify: signature Miller + final exp | 11.580 | 48.2% | 376.8 |
| Go random scalar generation | 0.030 | 0.1% | 1.0 |
| C context alloc+init | 0.020 | 0.1% | 0.7 |
| Go allocation + GC | 0.010 | 0.0% | 0.3 |
| cgo transition around avx_pairing_free_ctx | 0.010 | 0.0% | 0.3 |
| Go scheduler: idle/spinning Ps | 0.010 | 0.0% | 0.3 |
| cgo transition around avx_pairing_new_ctx | 0.010 | 0.0% | 0.3 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.010 | 0.0% | 0.3 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.010 | 0.0% | 0.3 |
| total timed | 24.010 | 100% | 781.2 |

## B:opt-n8: CPU profile buckets (ops=15900, sampled CPU=73.02s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 66.130 | 90.6% | 4159.1 |
| C final verify: signature Miller + final exp | 4.860 | 6.7% | 305.7 |
| Go scheduler: idle/spinning Ps | 0.980 | 1.3% | 61.6 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.260 | 0.4% | 16.4 |
| C context merge | 0.250 | 0.3% | 15.7 |
| Go random scalar generation | 0.190 | 0.3% | 11.9 |
| Go allocation + GC | 0.100 | 0.1% | 6.3 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.090 | 0.1% | 5.7 |
| C context free | 0.030 | 0.0% | 1.9 |
| C context alloc+init | 0.030 | 0.0% | 1.9 |
| Go range plan (worker count, split, env) | 0.020 | 0.0% | 1.3 |
| C context commit | 0.020 | 0.0% | 1.3 |
| cgo transition around avx_pairing_new_ctx | 0.020 | 0.0% | 1.3 |
| Go adapter buffer construction (copy sigs/pks, pools) | 0.010 | 0.0% | 0.6 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 0.6 |
| total timed | 73.000 | 100% | 4591.2 |

## B:opt-n32: CPU profile buckets (ops=6796, sampled CPU=83.08s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 80.040 | 96.4% | 11777.5 |
| C final verify: signature Miller + final exp | 2.320 | 2.8% | 341.4 |
| Go scheduler: idle/spinning Ps | 0.180 | 0.2% | 26.5 |
| Go random scalar generation | 0.170 | 0.2% | 25.0 |
| C context merge | 0.120 | 0.1% | 17.7 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.110 | 0.1% | 16.2 |
| Go allocation + GC | 0.050 | 0.1% | 7.4 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.030 | 0.0% | 4.4 |
| C context alloc+init | 0.010 | 0.0% | 1.5 |
| C context free | 0.010 | 0.0% | 1.5 |
| cgo transition around opt_accumulate | 0.010 | 0.0% | 1.5 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 1.5 |
| total timed | 83.060 | 100% | 12221.9 |

## B:opt-n1000: CPU profile buckets (ops=278, sampled CPU=91.44s, setup excluded=0.55s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 90.560 | 99.6% | 325755.4 |
| Go random scalar generation | 0.210 | 0.2% | 755.4 |
| C final verify: signature Miller + final exp | 0.100 | 0.1% | 359.7 |
| Go allocation + GC | 0.010 | 0.0% | 36.0 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.010 | 0.0% | 36.0 |
| total timed | 90.890 | 100% | 326942.4 |

## B:blst-n1: CPU profile buckets (ops=16327, sampled CPU=24.41s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C blst final verify | 11.450 | 46.9% | 701.3 |
| C blst per-item aggregate (+buffered Miller) | 6.930 | 28.4% | 424.5 |
| C blst commit (Miller of buffered pairs) | 4.800 | 19.7% | 294.0 |
| C blst decompress | 0.560 | 2.3% | 34.3 |
| Go scheduler: idle/spinning Ps | 0.410 | 1.7% | 25.1 |
| Go random scalar generation | 0.110 | 0.5% | 6.7 |
| Go allocation + GC | 0.070 | 0.3% | 4.3 |
| Go blst-binding glue | 0.020 | 0.1% | 1.2 |
| C other: go_pairing_init | 0.010 | 0.0% | 0.6 |
| cgo transition around blst_scalar_from_be_bytes | 0.010 | 0.0% | 0.6 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 0.6 |
| cgo transition around blst_pairing_finalverify | 0.010 | 0.0% | 0.6 |
| total timed | 24.390 | 100% | 1493.8 |

## B:blst-n8: CPU profile buckets (ops=6756, sampled CPU=57.51s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C blst per-item aggregate (+buffered Miller) | 31.590 | 54.9% | 4675.8 |
| C blst commit (Miller of buffered pairs) | 18.400 | 32.0% | 2723.5 |
| C blst final verify | 4.670 | 8.1% | 691.2 |
| C blst decompress | 1.600 | 2.8% | 236.8 |
| Go scheduler: idle/spinning Ps | 0.530 | 0.9% | 78.4 |
| Go random scalar generation | 0.300 | 0.5% | 44.4 |
| Go allocation + GC | 0.150 | 0.3% | 22.2 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.130 | 0.2% | 19.2 |
| C blst context merge | 0.040 | 0.1% | 5.9 |
| cgo transition around blst_p2_uncompress | 0.020 | 0.0% | 3.0 |
| C other: blst_scalar_from_be_bytes | 0.020 | 0.0% | 3.0 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 1.5 |
| cgo transition around blst_scalar_from_be_bytes | 0.010 | 0.0% | 1.5 |
| cgo transition around blst_pairing_chk_n_mul_n_aggr_pk_in_g1 | 0.010 | 0.0% | 1.5 |
| cgo transition around blst_pairing_finalverify | 0.010 | 0.0% | 1.5 |
| total timed | 57.490 | 100% | 8509.5 |

## B:blst-n32: CPU profile buckets (ops=2080, sampled CPU=62.93s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C blst per-item aggregate (+buffered Miller) | 57.270 | 91.0% | 27533.7 |
| C blst decompress | 2.940 | 4.7% | 1413.5 |
| C blst final verify | 1.570 | 2.5% | 754.8 |
| Go random scalar generation | 0.420 | 0.7% | 201.9 |
| C blst commit (Miller of buffered pairs) | 0.310 | 0.5% | 149.0 |
| Go scheduler: idle/spinning Ps | 0.200 | 0.3% | 96.2 |
| Go allocation + GC | 0.080 | 0.1% | 38.5 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.060 | 0.1% | 28.8 |
| Go blst-binding glue | 0.030 | 0.0% | 14.4 |
| C blst context merge | 0.010 | 0.0% | 4.8 |
| cgo transition around blst_p2_uncompress | 0.010 | 0.0% | 4.8 |
| C other: blst_scalar_from_be_bytes | 0.010 | 0.0% | 4.8 |
| total timed | 62.910 | 100% | 30245.2 |

## B:blst-n1000: CPU profile buckets (ops=76, sampled CPU=71.69s, setup excluded=0.55s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C blst per-item aggregate (+buffered Miller) | 66.690 | 93.7% | 877500.0 |
| C blst decompress | 3.600 | 5.1% | 47368.4 |
| Go random scalar generation | 0.320 | 0.4% | 4210.5 |
| Go scheduler: idle/spinning Ps | 0.190 | 0.3% | 2500.0 |
| C blst commit (Miller of buffered pairs) | 0.170 | 0.2% | 2236.8 |
| Go allocation + GC | 0.040 | 0.1% | 526.3 |
| C blst final verify | 0.040 | 0.1% | 526.3 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.030 | 0.0% | 394.7 |
| cgo transition around blst_scalar_from_be_bytes | 0.020 | 0.0% | 263.2 |
| cgo transition around blst_pairing_chk_n_mul_n_aggr_pk_in_g1 | 0.010 | 0.0% | 131.6 |
| Go blst-binding glue | 0.010 | 0.0% | 131.6 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 131.6 |
| cgo transition around blst_p2_uncompress | 0.010 | 0.0% | 131.6 |
| total timed | 71.140 | 100% | 936052.6 |

## B:optZ32-n8: CPU profile buckets (ops=12292, sampled CPU=76.99s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 70.230 | 91.2% | 5713.5 |
| C final verify: signature Miller + final exp | 5.280 | 6.9% | 429.5 |
| C context merge | 0.510 | 0.7% | 41.5 |
| Go scheduler: idle/spinning Ps | 0.350 | 0.5% | 28.5 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.240 | 0.3% | 19.5 |
| Go allocation + GC | 0.090 | 0.1% | 7.3 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.080 | 0.1% | 6.5 |
| Go random scalar generation | 0.060 | 0.1% | 4.9 |
| C context commit | 0.020 | 0.0% | 1.6 |
| Go adapter buffer construction (copy sigs/pks, pools) | 0.020 | 0.0% | 1.6 |
| C context free | 0.020 | 0.0% | 1.6 |
| C context alloc+init | 0.020 | 0.0% | 1.6 |
| cgo transition around avx_pairing_new_ctx | 0.010 | 0.0% | 0.8 |
| Go range plan (worker count, split, env) | 0.010 | 0.0% | 0.8 |
| cgo transition around opt_accumulate | 0.010 | 0.0% | 0.8 |
| cgo transition around opt_commit | 0.010 | 0.0% | 0.8 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 0.8 |
| total timed | 76.970 | 100% | 6261.8 |

## B:optZ32-n32: CPU profile buckets (ops=3703, sampled CPU=85.98s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 83.310 | 96.9% | 22498.0 |
| C final verify: signature Miller + final exp | 1.180 | 1.4% | 318.7 |
| C context merge | 0.560 | 0.7% | 151.2 |
| Go scheduler: idle/spinning Ps | 0.370 | 0.4% | 99.9 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.190 | 0.2% | 51.3 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.090 | 0.1% | 24.3 |
| Go random scalar generation | 0.060 | 0.1% | 16.2 |
| C context alloc+init | 0.040 | 0.0% | 10.8 |
| Go range plan (worker count, split, env) | 0.030 | 0.0% | 8.1 |
| cgo transition around opt_accumulate | 0.030 | 0.0% | 8.1 |
| Go other (harness, runtime misc) | 0.020 | 0.0% | 5.4 |
| Go adapter buffer construction (copy sigs/pks, pools) | 0.020 | 0.0% | 5.4 |
| C context free | 0.020 | 0.0% | 5.4 |
| cgo transition around avx_pairing_new_ctx | 0.010 | 0.0% | 2.7 |
| cgo transition around avx_pairing_merge_committed_ctx | 0.010 | 0.0% | 2.7 |
| Go allocation + GC | 0.010 | 0.0% | 2.7 |
| cgo transition around avx_pairing_free_ctx | 0.010 | 0.0% | 2.7 |
| total timed | 85.960 | 100% | 23213.6 |

## B:optW1-n1000: CPU profile buckets (ops=123, sampled CPU=92.63s, setup excluded=0.55s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 90.270 | 98.0% | 733902.4 |
| C context merge | 0.880 | 1.0% | 7154.5 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.210 | 0.2% | 1707.3 |
| C context alloc+init | 0.170 | 0.2% | 1382.1 |
| Go random scalar generation | 0.130 | 0.1% | 1056.9 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.120 | 0.1% | 975.6 |
| Go allocation + GC | 0.090 | 0.1% | 731.7 |
| Go scheduler: idle/spinning Ps | 0.060 | 0.1% | 487.8 |
| C final verify: signature Miller + final exp | 0.060 | 0.1% | 487.8 |
| cgo transition around avx_pairing_new_ctx | 0.030 | 0.0% | 243.9 |
| cgo transition around opt_accumulate | 0.020 | 0.0% | 162.6 |
| cgo transition around opt_commit | 0.010 | 0.0% | 81.3 |
| C context commit | 0.010 | 0.0% | 81.3 |
| cgo transition around avx_pairing_merge_committed_ctx | 0.010 | 0.0% | 81.3 |
| C context free | 0.010 | 0.0% | 81.3 |
| total timed | 92.080 | 100% | 748617.9 |

## B:opt-n1: CPU profile buckets (ops=30736, sampled CPU=24.03s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 12.320 | 51.3% | 400.8 |
| C final verify: signature Miller + final exp | 11.580 | 48.2% | 376.8 |
| Go random scalar generation | 0.030 | 0.1% | 1.0 |
| C context alloc+init | 0.020 | 0.1% | 0.7 |
| Go allocation + GC | 0.010 | 0.0% | 0.3 |
| cgo transition around avx_pairing_free_ctx | 0.010 | 0.0% | 0.3 |
| Go scheduler: idle/spinning Ps | 0.010 | 0.0% | 0.3 |
| cgo transition around avx_pairing_new_ctx | 0.010 | 0.0% | 0.3 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.010 | 0.0% | 0.3 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.010 | 0.0% | 0.3 |
| total timed | 24.010 | 100% | 781.2 |

## B:opt-n8: CPU profile buckets (ops=15900, sampled CPU=73.02s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 66.130 | 90.6% | 4159.1 |
| C final verify: signature Miller + final exp | 4.860 | 6.7% | 305.7 |
| Go scheduler: idle/spinning Ps | 0.980 | 1.3% | 61.6 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.260 | 0.4% | 16.4 |
| C context merge | 0.250 | 0.3% | 15.7 |
| Go random scalar generation | 0.190 | 0.3% | 11.9 |
| Go allocation + GC | 0.100 | 0.1% | 6.3 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.090 | 0.1% | 5.7 |
| C context free | 0.030 | 0.0% | 1.9 |
| C context alloc+init | 0.030 | 0.0% | 1.9 |
| Go range plan (worker count, split, env) | 0.020 | 0.0% | 1.3 |
| C context commit | 0.020 | 0.0% | 1.3 |
| cgo transition around avx_pairing_new_ctx | 0.020 | 0.0% | 1.3 |
| Go adapter buffer construction (copy sigs/pks, pools) | 0.010 | 0.0% | 0.6 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 0.6 |
| total timed | 73.000 | 100% | 4591.2 |

## B:opt-n32: CPU profile buckets (ops=6796, sampled CPU=83.08s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 80.040 | 96.4% | 11777.5 |
| C final verify: signature Miller + final exp | 2.320 | 2.8% | 341.4 |
| Go scheduler: idle/spinning Ps | 0.180 | 0.2% | 26.5 |
| Go random scalar generation | 0.170 | 0.2% | 25.0 |
| C context merge | 0.120 | 0.1% | 17.7 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.110 | 0.1% | 16.2 |
| Go allocation + GC | 0.050 | 0.1% | 7.4 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.030 | 0.0% | 4.4 |
| C context alloc+init | 0.010 | 0.0% | 1.5 |
| C context free | 0.010 | 0.0% | 1.5 |
| cgo transition around opt_accumulate | 0.010 | 0.0% | 1.5 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 1.5 |
| total timed | 83.060 | 100% | 12221.9 |

## B:opt-n1000: CPU profile buckets (ops=278, sampled CPU=91.44s, setup excluded=0.55s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 90.560 | 99.6% | 325755.4 |
| Go random scalar generation | 0.210 | 0.2% | 755.4 |
| C final verify: signature Miller + final exp | 0.100 | 0.1% | 359.7 |
| Go allocation + GC | 0.010 | 0.0% | 36.0 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.010 | 0.0% | 36.0 |
| total timed | 90.890 | 100% | 326942.4 |

## B:blst-n1: CPU profile buckets (ops=16327, sampled CPU=24.41s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C blst final verify | 11.450 | 46.9% | 701.3 |
| C blst per-item aggregate (+buffered Miller) | 6.930 | 28.4% | 424.5 |
| C blst commit (Miller of buffered pairs) | 4.800 | 19.7% | 294.0 |
| C blst decompress | 0.560 | 2.3% | 34.3 |
| Go scheduler: idle/spinning Ps | 0.410 | 1.7% | 25.1 |
| Go random scalar generation | 0.110 | 0.5% | 6.7 |
| Go allocation + GC | 0.070 | 0.3% | 4.3 |
| Go blst-binding glue | 0.020 | 0.1% | 1.2 |
| C other: go_pairing_init | 0.010 | 0.0% | 0.6 |
| cgo transition around blst_scalar_from_be_bytes | 0.010 | 0.0% | 0.6 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 0.6 |
| cgo transition around blst_pairing_finalverify | 0.010 | 0.0% | 0.6 |
| total timed | 24.390 | 100% | 1493.8 |

## B:blst-n8: CPU profile buckets (ops=6756, sampled CPU=57.51s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C blst per-item aggregate (+buffered Miller) | 31.590 | 54.9% | 4675.8 |
| C blst commit (Miller of buffered pairs) | 18.400 | 32.0% | 2723.5 |
| C blst final verify | 4.670 | 8.1% | 691.2 |
| C blst decompress | 1.600 | 2.8% | 236.8 |
| Go scheduler: idle/spinning Ps | 0.530 | 0.9% | 78.4 |
| Go random scalar generation | 0.300 | 0.5% | 44.4 |
| Go allocation + GC | 0.150 | 0.3% | 22.2 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.130 | 0.2% | 19.2 |
| C blst context merge | 0.040 | 0.1% | 5.9 |
| cgo transition around blst_p2_uncompress | 0.020 | 0.0% | 3.0 |
| C other: blst_scalar_from_be_bytes | 0.020 | 0.0% | 3.0 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 1.5 |
| cgo transition around blst_scalar_from_be_bytes | 0.010 | 0.0% | 1.5 |
| cgo transition around blst_pairing_chk_n_mul_n_aggr_pk_in_g1 | 0.010 | 0.0% | 1.5 |
| cgo transition around blst_pairing_finalverify | 0.010 | 0.0% | 1.5 |
| total timed | 57.490 | 100% | 8509.5 |

## B:blst-n32: CPU profile buckets (ops=2080, sampled CPU=62.93s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C blst per-item aggregate (+buffered Miller) | 57.270 | 91.0% | 27533.7 |
| C blst decompress | 2.940 | 4.7% | 1413.5 |
| C blst final verify | 1.570 | 2.5% | 754.8 |
| Go random scalar generation | 0.420 | 0.7% | 201.9 |
| C blst commit (Miller of buffered pairs) | 0.310 | 0.5% | 149.0 |
| Go scheduler: idle/spinning Ps | 0.200 | 0.3% | 96.2 |
| Go allocation + GC | 0.080 | 0.1% | 38.5 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.060 | 0.1% | 28.8 |
| Go blst-binding glue | 0.030 | 0.0% | 14.4 |
| C blst context merge | 0.010 | 0.0% | 4.8 |
| cgo transition around blst_p2_uncompress | 0.010 | 0.0% | 4.8 |
| C other: blst_scalar_from_be_bytes | 0.010 | 0.0% | 4.8 |
| total timed | 62.910 | 100% | 30245.2 |

## B:blst-n1000: CPU profile buckets (ops=76, sampled CPU=71.69s, setup excluded=0.55s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C blst per-item aggregate (+buffered Miller) | 66.690 | 93.7% | 877500.0 |
| C blst decompress | 3.600 | 5.1% | 47368.4 |
| Go random scalar generation | 0.320 | 0.4% | 4210.5 |
| Go scheduler: idle/spinning Ps | 0.190 | 0.3% | 2500.0 |
| C blst commit (Miller of buffered pairs) | 0.170 | 0.2% | 2236.8 |
| Go allocation + GC | 0.040 | 0.1% | 526.3 |
| C blst final verify | 0.040 | 0.1% | 526.3 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.030 | 0.0% | 394.7 |
| cgo transition around blst_scalar_from_be_bytes | 0.020 | 0.0% | 263.2 |
| cgo transition around blst_pairing_chk_n_mul_n_aggr_pk_in_g1 | 0.010 | 0.0% | 131.6 |
| Go blst-binding glue | 0.010 | 0.0% | 131.6 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 131.6 |
| cgo transition around blst_p2_uncompress | 0.010 | 0.0% | 131.6 |
| total timed | 71.140 | 100% | 936052.6 |

## B:optZ32-n8: CPU profile buckets (ops=12292, sampled CPU=76.99s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 70.230 | 91.2% | 5713.5 |
| C final verify: signature Miller + final exp | 5.280 | 6.9% | 429.5 |
| C context merge | 0.510 | 0.7% | 41.5 |
| Go scheduler: idle/spinning Ps | 0.350 | 0.5% | 28.5 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.240 | 0.3% | 19.5 |
| Go allocation + GC | 0.090 | 0.1% | 7.3 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.080 | 0.1% | 6.5 |
| Go random scalar generation | 0.060 | 0.1% | 4.9 |
| C context commit | 0.020 | 0.0% | 1.6 |
| Go adapter buffer construction (copy sigs/pks, pools) | 0.020 | 0.0% | 1.6 |
| C context free | 0.020 | 0.0% | 1.6 |
| C context alloc+init | 0.020 | 0.0% | 1.6 |
| cgo transition around avx_pairing_new_ctx | 0.010 | 0.0% | 0.8 |
| Go range plan (worker count, split, env) | 0.010 | 0.0% | 0.8 |
| cgo transition around opt_accumulate | 0.010 | 0.0% | 0.8 |
| cgo transition around opt_commit | 0.010 | 0.0% | 0.8 |
| Go other (harness, runtime misc) | 0.010 | 0.0% | 0.8 |
| total timed | 76.970 | 100% | 6261.8 |

## B:optZ32-n32: CPU profile buckets (ops=3703, sampled CPU=85.98s, setup excluded=0.02s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 83.310 | 96.9% | 22498.0 |
| C final verify: signature Miller + final exp | 1.180 | 1.4% | 318.7 |
| C context merge | 0.560 | 0.7% | 151.2 |
| Go scheduler: idle/spinning Ps | 0.370 | 0.4% | 99.9 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.190 | 0.2% | 51.3 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.090 | 0.1% | 24.3 |
| Go random scalar generation | 0.060 | 0.1% | 16.2 |
| C context alloc+init | 0.040 | 0.0% | 10.8 |
| Go range plan (worker count, split, env) | 0.030 | 0.0% | 8.1 |
| cgo transition around opt_accumulate | 0.030 | 0.0% | 8.1 |
| Go other (harness, runtime misc) | 0.020 | 0.0% | 5.4 |
| Go adapter buffer construction (copy sigs/pks, pools) | 0.020 | 0.0% | 5.4 |
| C context free | 0.020 | 0.0% | 5.4 |
| cgo transition around avx_pairing_new_ctx | 0.010 | 0.0% | 2.7 |
| cgo transition around avx_pairing_merge_committed_ctx | 0.010 | 0.0% | 2.7 |
| Go allocation + GC | 0.010 | 0.0% | 2.7 |
| cgo transition around avx_pairing_free_ctx | 0.010 | 0.0% | 2.7 |
| total timed | 85.960 | 100% | 23213.6 |

## B:optW1-n1000: CPU profile buckets (ops=123, sampled CPU=92.63s, setup excluded=0.55s)

| bucket | CPU s | share of timed CPU | CPU us per VMS call |
|---|---:|---:|---:|
| C range kernel: decompress+subgroup+hash+scalar-mul+Miller | 90.270 | 98.0% | 733902.4 |
| C context merge | 0.880 | 1.0% | 7154.5 |
| Go scheduler: goroutine create/park/wake, channels, syscall entry | 0.210 | 0.2% | 1707.3 |
| C context alloc+init | 0.170 | 0.2% | 1382.1 |
| Go random scalar generation | 0.130 | 0.1% | 1056.9 |
| Go adapter orchestration (ranges, ctx wrappers, merge tree) | 0.120 | 0.1% | 975.6 |
| Go allocation + GC | 0.090 | 0.1% | 731.7 |
| Go scheduler: idle/spinning Ps | 0.060 | 0.1% | 487.8 |
| C final verify: signature Miller + final exp | 0.060 | 0.1% | 487.8 |
| cgo transition around avx_pairing_new_ctx | 0.030 | 0.0% | 243.9 |
| cgo transition around opt_accumulate | 0.020 | 0.0% | 162.6 |
| cgo transition around opt_commit | 0.010 | 0.0% | 81.3 |
| C context commit | 0.010 | 0.0% | 81.3 |
| cgo transition around avx_pairing_merge_committed_ctx | 0.010 | 0.0% | 81.3 |
| C context free | 0.010 | 0.0% | 81.3 |
| total timed | 92.080 | 100% | 748617.9 |

