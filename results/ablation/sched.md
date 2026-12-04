## T:opt-n8: scheduler latency (runnable->running), ops=1575
```
Main binary filename not available.
Type: delay
Showing nodes accounting for 29116.30us, 99.66% of 29215.82us total
Dropped 30 nodes (cum <= 146.08us)
Showing top 15 nodes out of 20
      flat  flat%   sum%        cum   cum%
18249.48us 62.46% 62.46% 18249.48us 62.46%  runtime.chansend1
 4758.08us 16.29% 78.75%  6413.63us 21.95%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.multipleAggregateVerifyMinPkCompressedSigs
 3318.47us 11.36% 90.11%  3318.47us 11.36%  sync.(*WaitGroup).Add
 1655.55us  5.67% 95.78%  1655.55us  5.67%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.mergeCommittedPairingCtxsTree
  643.71us  2.20% 97.98%   643.71us  2.20%  runtime.traceLocker.stack
  482.88us  1.65% 99.63%   482.88us  1.65%  runtime.systemstack_switch
    8.13us 0.028% 99.66%  1052.86us  3.60%  runtime.gcMarkDone
         0     0% 99.66%  6413.63us 21.95%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures
         0     0% 99.66%  6413.63us 21.95%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.multipleVerifyWithAVXMinPk
         0     0% 99.66%  6413.63us 21.95%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.MultipleAggregateVerifyMinPkCompressedSigs4
         0     0% 99.66%  3318.47us 11.36%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.mergeCommittedPairingCtxsTree.func1
         0     0% 99.66% 18202.95us 62.31%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.multipleAggregateVerifyMinPkCompressedSigs.func1
         0     0% 99.66%  6413.63us 21.95%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst_test.BenchmarkVerifyMultipleSignatures_SmallBatches.func1
         0     0% 99.66%  1052.86us  3.60%  runtime.gcBgMarkWorker
         0     0% 99.66%  1044.73us  3.58%  runtime.gcMarkTermination
```

## T:opt-n32: scheduler latency (runnable->running), ops=685
```
Main binary filename not available.
Type: delay
Showing nodes accounting for 14870.42us, 99.45% of 14953.36us total
Dropped 40 nodes (cum <= 74.77us)
Showing top 15 nodes out of 23
      flat  flat%   sum%        cum   cum%
 8755.02us 58.55% 58.55%  8755.02us 58.55%  runtime.chansend1
 2191.23us 14.65% 73.20%  2918.97us 19.52%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.multipleAggregateVerifyMinPkCompressedSigs
 1814.46us 12.13% 85.34%  1814.46us 12.13%  sync.(*WaitGroup).Add
  741.82us  4.96% 90.30%   741.82us  4.96%  runtime.traceLocker.stack
  727.74us  4.87% 95.16%   727.74us  4.87%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.mergeCommittedPairingCtxsTree
  630.91us  4.22% 99.38%   630.91us  4.22%  runtime.systemstack_switch
    9.22us 0.062% 99.45%  1268.61us  8.48%  runtime.gcMarkDone
         0     0% 99.45%  2918.97us 19.52%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures
         0     0% 99.45%  2918.97us 19.52%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.multipleVerifyWithAVXMinPk
         0     0% 99.45%  2918.97us 19.52%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.MultipleAggregateVerifyMinPkCompressedSigs4
         0     0% 99.45%  1814.46us 12.13%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.mergeCommittedPairingCtxsTree.func1
         0     0% 99.45%  8647.06us 57.83%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.multipleAggregateVerifyMinPkCompressedSigs.func1
         0     0% 99.45%  2918.97us 19.52%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst_test.BenchmarkVerifyMultipleSignatures_SmallBatches.func1
         0     0% 99.45%   112.32us  0.75%  runtime.GC
         0     0% 99.45%  1268.61us  8.48%  runtime.gcBgMarkWorker
```

## T:blst-n8: scheduler latency (runnable->running), ops=672
```
Main binary filename not available.
Type: delay
Showing nodes accounting for 49461.93us, 99.81% of 49554.92us total
Dropped 36 nodes (cum <= 247.77us)
Showing top 15 nodes out of 26
      flat  flat%   sum%        cum   cum%
13589.51us 27.42% 27.42% 13589.51us 27.42%  sync.(*Mutex).Unlock
13456.57us 27.15% 54.58% 13456.57us 27.15%  runtime.chansend1
13062.53us 26.36% 80.94% 13062.53us 26.36%  runtime.Gosched
 4563.69us  9.21% 90.15%  4563.69us  9.21%  github.com/supranational/blst/bindings/go.multipleAggregateVerifyPkInG1
 2871.62us  5.79% 95.94%  2871.62us  5.79%  runtime.systemstack_switch
 1255.36us  2.53% 98.48%  1272.26us  2.57%  github.com/supranational/blst/bindings/go.(*P2Affine).BatchUncompress
  662.66us  1.34% 99.81%   662.66us  1.34%  runtime.traceLocker.stack
         0     0% 99.81%  5835.94us 11.78%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures
         0     0% 99.81% 13589.51us 27.42%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures.func2
         0     0% 99.81%  5835.94us 11.78%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst_test.BenchmarkVerifyMultipleSignatures_SmallBatches.func1
         0     0% 99.81%  7865.02us 15.87%  github.com/supranational/blst/bindings/go.(*P2Affine).BatchUncompress.func1
         0     0% 99.81%  4563.69us  9.21%  github.com/supranational/blst/bindings/go.(*P2Affine).MultipleAggregateVerify
         0     0% 99.81% 13589.51us 27.42%  github.com/supranational/blst/bindings/go.(*P2Affine).MultipleAggregateVerify.func1
         0     0% 99.81%   947.97us  1.91%  github.com/supranational/blst/bindings/go.PairingCtx
         0     0% 99.81% 33103.11us 66.80%  github.com/supranational/blst/bindings/go.multipleAggregateVerifyPkInG1.func1
```

## T:blst-n32: scheduler latency (runnable->running), ops=207
```
Main binary filename not available.
Type: delay
Showing nodes accounting for 31.17ms, 99.65% of 31.28ms total
Dropped 21 nodes (cum <= 0.16ms)
Showing top 15 nodes out of 38
      flat  flat%   sum%        cum   cum%
   14.08ms 45.01% 45.01%    14.08ms 45.01%  runtime.Gosched
    4.28ms 13.69% 58.70%     4.28ms 13.69%  sync.(*Mutex).Unlock
    3.57ms 11.42% 70.13%     3.57ms 11.42%  runtime.chansend1
    3.55ms 11.36% 81.49%     3.55ms 11.36%  runtime.systemstack_switch
    2.38ms  7.62% 89.10%     6.25ms 19.99%  runtime.gcMarkDone
    1.82ms  5.81% 94.91%     1.82ms  5.81%  github.com/supranational/blst/bindings/go.multipleAggregateVerifyPkInG1
    0.75ms  2.40% 97.31%     0.75ms  2.40%  runtime.traceLocker.stack
    0.44ms  1.40% 98.71%     0.44ms  1.40%  github.com/supranational/blst/bindings/go.(*P2Affine).BatchUncompress
    0.30ms  0.94% 99.65%     0.30ms  0.94%  errors.Is
         0     0% 99.65%     0.30ms  0.94%  crypto/internal/sysrand.Read
         0     0% 99.65%     0.30ms  0.94%  crypto/internal/sysrand.read
         0     0% 99.65%     0.30ms  0.94%  crypto/rand.(*reader).Read
         0     0% 99.65%     0.30ms  0.94%  encoding/binary.Read
         0     0% 99.65%     2.25ms  7.21%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures
         0     0% 99.65%     4.57ms 14.61%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures.func2
```

## T:opt-n8: scheduler latency (runnable->running), ops=1575
```
Main binary filename not available.
Type: delay
Showing nodes accounting for 29116.30us, 99.66% of 29215.82us total
Dropped 30 nodes (cum <= 146.08us)
Showing top 15 nodes out of 20
      flat  flat%   sum%        cum   cum%
18249.48us 62.46% 62.46% 18249.48us 62.46%  runtime.chansend1
 4758.08us 16.29% 78.75%  6413.63us 21.95%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.multipleAggregateVerifyMinPkCompressedSigs
 3318.47us 11.36% 90.11%  3318.47us 11.36%  sync.(*WaitGroup).Add
 1655.55us  5.67% 95.78%  1655.55us  5.67%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.mergeCommittedPairingCtxsTree
  643.71us  2.20% 97.98%   643.71us  2.20%  runtime.traceLocker.stack
  482.88us  1.65% 99.63%   482.88us  1.65%  runtime.systemstack_switch
    8.13us 0.028% 99.66%  1052.86us  3.60%  runtime.gcMarkDone
         0     0% 99.66%  6413.63us 21.95%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures
         0     0% 99.66%  6413.63us 21.95%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.multipleVerifyWithAVXMinPk
         0     0% 99.66%  6413.63us 21.95%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.MultipleAggregateVerifyMinPkCompressedSigs4
         0     0% 99.66%  3318.47us 11.36%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.mergeCommittedPairingCtxsTree.func1
         0     0% 99.66% 18202.95us 62.31%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.multipleAggregateVerifyMinPkCompressedSigs.func1
         0     0% 99.66%  6413.63us 21.95%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst_test.BenchmarkVerifyMultipleSignatures_SmallBatches.func1
         0     0% 99.66%  1052.86us  3.60%  runtime.gcBgMarkWorker
         0     0% 99.66%  1044.73us  3.58%  runtime.gcMarkTermination
```

## T:opt-n32: scheduler latency (runnable->running), ops=685
```
Main binary filename not available.
Type: delay
Showing nodes accounting for 14870.42us, 99.45% of 14953.36us total
Dropped 40 nodes (cum <= 74.77us)
Showing top 15 nodes out of 23
      flat  flat%   sum%        cum   cum%
 8755.02us 58.55% 58.55%  8755.02us 58.55%  runtime.chansend1
 2191.23us 14.65% 73.20%  2918.97us 19.52%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.multipleAggregateVerifyMinPkCompressedSigs
 1814.46us 12.13% 85.34%  1814.46us 12.13%  sync.(*WaitGroup).Add
  741.82us  4.96% 90.30%   741.82us  4.96%  runtime.traceLocker.stack
  727.74us  4.87% 95.16%   727.74us  4.87%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.mergeCommittedPairingCtxsTree
  630.91us  4.22% 99.38%   630.91us  4.22%  runtime.systemstack_switch
    9.22us 0.062% 99.45%  1268.61us  8.48%  runtime.gcMarkDone
         0     0% 99.45%  2918.97us 19.52%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures
         0     0% 99.45%  2918.97us 19.52%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.multipleVerifyWithAVXMinPk
         0     0% 99.45%  2918.97us 19.52%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.MultipleAggregateVerifyMinPkCompressedSigs4
         0     0% 99.45%  1814.46us 12.13%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.mergeCommittedPairingCtxsTree.func1
         0     0% 99.45%  8647.06us 57.83%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge.multipleAggregateVerifyMinPkCompressedSigs.func1
         0     0% 99.45%  2918.97us 19.52%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst_test.BenchmarkVerifyMultipleSignatures_SmallBatches.func1
         0     0% 99.45%   112.32us  0.75%  runtime.GC
         0     0% 99.45%  1268.61us  8.48%  runtime.gcBgMarkWorker
```

## T:blst-n8: scheduler latency (runnable->running), ops=672
```
Main binary filename not available.
Type: delay
Showing nodes accounting for 49461.93us, 99.81% of 49554.92us total
Dropped 36 nodes (cum <= 247.77us)
Showing top 15 nodes out of 26
      flat  flat%   sum%        cum   cum%
13589.51us 27.42% 27.42% 13589.51us 27.42%  sync.(*Mutex).Unlock
13456.57us 27.15% 54.58% 13456.57us 27.15%  runtime.chansend1
13062.53us 26.36% 80.94% 13062.53us 26.36%  runtime.Gosched
 4563.69us  9.21% 90.15%  4563.69us  9.21%  github.com/supranational/blst/bindings/go.multipleAggregateVerifyPkInG1
 2871.62us  5.79% 95.94%  2871.62us  5.79%  runtime.systemstack_switch
 1255.36us  2.53% 98.48%  1272.26us  2.57%  github.com/supranational/blst/bindings/go.(*P2Affine).BatchUncompress
  662.66us  1.34% 99.81%   662.66us  1.34%  runtime.traceLocker.stack
         0     0% 99.81%  5835.94us 11.78%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures
         0     0% 99.81% 13589.51us 27.42%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures.func2
         0     0% 99.81%  5835.94us 11.78%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst_test.BenchmarkVerifyMultipleSignatures_SmallBatches.func1
         0     0% 99.81%  7865.02us 15.87%  github.com/supranational/blst/bindings/go.(*P2Affine).BatchUncompress.func1
         0     0% 99.81%  4563.69us  9.21%  github.com/supranational/blst/bindings/go.(*P2Affine).MultipleAggregateVerify
         0     0% 99.81% 13589.51us 27.42%  github.com/supranational/blst/bindings/go.(*P2Affine).MultipleAggregateVerify.func1
         0     0% 99.81%   947.97us  1.91%  github.com/supranational/blst/bindings/go.PairingCtx
         0     0% 99.81% 33103.11us 66.80%  github.com/supranational/blst/bindings/go.multipleAggregateVerifyPkInG1.func1
```

## T:blst-n32: scheduler latency (runnable->running), ops=207
```
Main binary filename not available.
Type: delay
Showing nodes accounting for 31.17ms, 99.65% of 31.28ms total
Dropped 21 nodes (cum <= 0.16ms)
Showing top 15 nodes out of 38
      flat  flat%   sum%        cum   cum%
   14.08ms 45.01% 45.01%    14.08ms 45.01%  runtime.Gosched
    4.28ms 13.69% 58.70%     4.28ms 13.69%  sync.(*Mutex).Unlock
    3.57ms 11.42% 70.13%     3.57ms 11.42%  runtime.chansend1
    3.55ms 11.36% 81.49%     3.55ms 11.36%  runtime.systemstack_switch
    2.38ms  7.62% 89.10%     6.25ms 19.99%  runtime.gcMarkDone
    1.82ms  5.81% 94.91%     1.82ms  5.81%  github.com/supranational/blst/bindings/go.multipleAggregateVerifyPkInG1
    0.75ms  2.40% 97.31%     0.75ms  2.40%  runtime.traceLocker.stack
    0.44ms  1.40% 98.71%     0.44ms  1.40%  github.com/supranational/blst/bindings/go.(*P2Affine).BatchUncompress
    0.30ms  0.94% 99.65%     0.30ms  0.94%  errors.Is
         0     0% 99.65%     0.30ms  0.94%  crypto/internal/sysrand.Read
         0     0% 99.65%     0.30ms  0.94%  crypto/internal/sysrand.read
         0     0% 99.65%     0.30ms  0.94%  crypto/rand.(*reader).Read
         0     0% 99.65%     0.30ms  0.94%  encoding/binary.Read
         0     0% 99.65%     2.25ms  7.21%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures
         0     0% 99.65%     4.57ms 14.61%  github.com/OffchainLabs/prysm/v7/crypto/bls/blst.VerifyMultipleSignatures.func2
```

