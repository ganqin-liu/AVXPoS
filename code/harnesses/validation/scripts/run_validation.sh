#!/bin/bash
# Revision validation campaign (correctness only), on the i3, against a COPY of the revision library
# (opt-lib/fi @ c7c0737 -> validation-campaign/avxpos4). Protocol = earlier validation-campaign (run on Zen 5 then) as
# published in code/harnesses/validation (zen5_rerun.sh, zen5_campaign_build.sh, zen5_campaign_run.sh,
# zen5_fuzz_coverage.sh), with i3 adaptations: compiler /opt/gcc-13.3 (build_prysm4.py's own), GOMAXPROCS=4 and
# fuzz -parallel 4 (the i3 has 4 hardware threads; Zen 5 used 8), no nice. CPU heavy: never during a timed benchmark.
set -o pipefail
R=$WORK; W=$R/validation-campaign; A=$W/avxpos4; P=$A/integration/prysm; L=$W/logs; RES=$W/results
AV=${LIBRARY:?set LIBRARY to the code/library directory of this repository}/integration/prysm/crypto/bls/blst   # campaign tests
export ARTIFACT=$ARTIFACT PATH=/usr/local/go/bin:/opt/gcc-13.3/bin:/usr/bin:/bin
mkdir -p $L $RES
step() { echo "=== $(date -u +%FT%TZ) $*"; }
GOENVV=(GOTOOLCHAIN=local GOENV=off GOFLAGS= GOAMD64=v1 CGO_ENABLED=1 CC=/opt/gcc-13.3/bin/gcc "CGO_CFLAGS=-O2 -g -D__BLST_PORTABLE__" "CGO_CFLAGS_ALLOW=(-m(bmi2|adx|avx512(f|dq|bw|vl|ifma))|-mtune=native|-z|noexecstack|-fwrapv)")
{
step "copy revision library (excluding build/results)"
rsync -a --delete --exclude build --exclude results --exclude __pycache__ $R/opt-lib/fi/ $A/
(cd $R/opt-lib/fi && git log -1 --format='%H %s') > $W/source.txt; cat $W/source.txt
cd $A
step "check-generated"
make check-generated ARTIFACT_ROOT=$ARTIFACT BLST_ROOT=$ARTIFACT > $L/01-check-generated.log 2>&1; echo rc=$?
step "build trace (library + Go trace test binary)"
python3 scripts/build_prysm4.py --trace > $L/02-build-trace.log 2>&1; echo rc=$?
sha256sum build/go/libavxpos4_vms8.a
step "validate_avxpos4.py --sanitizers (C tests, archive audit, Go ^TestOpt, ASan/UBSan/LSan)"
python3 scripts/validate_avxpos4.py --sanitizers --output-dir $RES/rerun-c > $L/03-validate.log 2>&1; echo rc=$?
tail -5 $L/03-validate.log
step "build race"
python3 scripts/build_prysm4.py --race --skip-library --output-dir $A/build/prysm4-rerun > $L/04-build-race.log 2>&1; echo rc=$?
step "run race ^TestOpt"
PRYSM_BLS_BACKEND=opt GOMAXPROCS=4 GOEXPERIMENT=cgocheck2 $A/build/prysm4-rerun/prysm-blst-race.test -test.run='^TestOpt' -test.count=1 -test.v > $L/05-go-race.log 2>&1; echo rc=$?
grep -c '^--- PASS' $L/05-go-race.log; grep -c '^--- FAIL' $L/05-go-race.log; grep -c 'WARNING: DATA RACE' $L/05-go-race.log
step "build production"
python3 scripts/build_prysm4.py --skip-library --output-dir $A/build/prysm4-rerun > $L/06-build-production.log 2>&1; echo rc=$?
step "run production selection"
PRYSM_BLS_BACKEND=opt GOMAXPROCS=4 $A/build/prysm4-rerun/prysm-blst-production.test '-test.run=^(TestBackendFinalRuntimeFallback|TestSelectBackend|TestAVXBackendAvailabilityMatchesRuntimeFeatures|TestSignVerify|TestAggregateVerify|TestAggregateVerify_CompressedSignatures|TestFastAggregateVerify|TestVerifyCompressed|TestVerifySingleSignature_InvalidSignature|TestVerifySingleSignature_ValidSignature|TestMultipleSignatureVerification|TestFastAggregateVerify_ReturnsFalseOnEmptyPubKeyList|TestEth2FastAggregateVerify|TestEth2FastAggregateVerify_ReturnsFalseOnEmptyPubKeyList|TestEth2FastAggregateVerify_ReturnsTrueOnG2PointAtInfinity|TestSignatureFromBytes|TestSignatureFromBytesNoValidation|TestMultipleSignatureFromBytes|TestCopy|TestPublicKeyFromBytes|TestPublicKey_Copy|TestPublicKey_Aggregate|TestPublicKey_Aggregation_NoCorruption|TestPublicKeysEmpty|TestMarshalUnmarshal|TestSecretKeyFromBytes|TestSerialize|TestZeroKey)$' -test.count=1 -test.v > $L/07-go-production.log 2>&1; echo rc=$?
grep -c '^--- PASS' $L/07-go-production.log; grep -c '^--- SKIP' $L/07-go-production.log; grep -c '^--- FAIL' $L/07-go-production.log
step "install campaign tests (from the repository) into the copy"
cp $AV/backend4_campaign_test.go $AV/backend4_campaign_fuzz_test.go $P/crypto/bls/blst/
sha256sum $P/crypto/bls/blst/backend4_campaign_test.go $P/crypto/bls/blst/backend4_campaign_fuzz_test.go
(cd $P && gofmt -l crypto/bls/blst/backend4_campaign_test.go crypto/bls/blst/backend4_campaign_fuzz_test.go)
(cd $P && env "${GOENVV[@]}" go vet -tags opttest ./crypto/bls/blst > $L/19-campaign-vet.log 2>&1; echo vet rc=$?)
step "build campaign trace + race binaries"
python3 scripts/build_prysm4.py --trace --skip-library --output-dir $A/build/prysm4-campaign > $L/10-build-campaign-trace.log 2>&1; echo rc=$?
python3 scripts/build_prysm4.py --race --skip-library --output-dir $A/build/prysm4-campaign > $L/11-build-campaign-race.log 2>&1; echo rc=$?
sha256sum $A/build/prysm4-campaign/*.test $A/build/go/libavxpos4_vms8.a | tee $W/binaries.sha256
mkdir -p $RES/campaign-quick $RES/campaign-full $RES/campaign-race $RES/fuzz
step "quick smoke"
CAMPAIGN_QUICK=1 CAMPAIGN_OUT=$RES/campaign-quick PRYSM_BLS_BACKEND=opt GOMAXPROCS=4 $A/build/prysm4-campaign/prysm-blst-trace.test -test.run='^TestCampaign' -test.count=1 -test.v > $L/12-campaign-quick.log 2>&1; echo quick rc=$?
grep -E 'CAMPAIGN' $L/12-campaign-quick.log
step "full matrix + inactive lanes (trace build)"
CAMPAIGN_OUT=$RES/campaign-full PRYSM_BLS_BACKEND=opt GOMAXPROCS=4 $A/build/prysm4-campaign/prysm-blst-trace.test -test.run='^TestCampaign' -test.count=1 -test.v -test.timeout 6h > $L/13-campaign-full.log 2>&1; echo rc=$?
grep CAMPAIGN $L/13-campaign-full.log
step "full matrix + inactive lanes (race build, cgocheck2)"
CAMPAIGN_OUT=$RES/campaign-race PRYSM_BLS_BACKEND=opt GOMAXPROCS=4 GOEXPERIMENT=cgocheck2 $A/build/prysm4-campaign/prysm-blst-race.test -test.run='^TestCampaign' -test.count=1 -test.v -test.timeout 8h > $L/14-campaign-race.log 2>&1; echo rc=$?
grep CAMPAIGN $L/14-campaign-race.log; grep -c 'WARNING: DATA RACE' $L/14-campaign-race.log
cd $P
C=$(env "${GOENVV[@]}" go env GOCACHE)/fuzz/github.com/OffchainLabs/prysm/v7/crypto/bls/blst
step "fuzz cache before: $(ls $C 2>/dev/null | tr '\n' ' ')"
for f in FuzzCampaignVMS FuzzCampaignEncoding; do echo "$f pre-existing entries: $(ls $C/$f 2>/dev/null | wc -l)"; done
step "fuzz FuzzCampaignVMS 30m"
env "${GOENVV[@]}" PRYSM_BLS_BACKEND=opt GOMAXPROCS=4 go test -tags opttest -run '^$' -fuzz '^FuzzCampaignVMS$' -fuzztime 30m -parallel 4 ./crypto/bls/blst > $L/15-fuzz-vms.log 2>&1; echo rc=$?
tail -3 $L/15-fuzz-vms.log
step "fuzz FuzzCampaignEncoding 30m"
env "${GOENVV[@]}" PRYSM_BLS_BACKEND=opt GOMAXPROCS=4 go test -tags opttest -run '^$' -fuzz '^FuzzCampaignEncoding$' -fuzztime 30m -parallel 4 ./crypto/bls/blst > $L/16-fuzz-encoding.log 2>&1; echo rc=$?
tail -3 $L/16-fuzz-encoding.log
ls -R $P/crypto/bls/blst/testdata 2>/dev/null | head
for f in FuzzCampaignVMS FuzzCampaignEncoding; do mkdir -p $RES/fuzz/corpus/$f; cp $C/$f/* $RES/fuzz/corpus/$f/ 2>/dev/null; echo "$f corpus entries now: $(ls $RES/fuzz/corpus/$f | wc -l)"; done
step "done"
} > $L/00-driver.log 2>&1
echo "VALIDATION DONE $(date)"
