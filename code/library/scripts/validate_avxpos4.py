#!/usr/bin/env python3
"""Correctness-only validation of the verified native profile and Prysm API."""
import argparse
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess

from build_prysm4 import build_library, environment
from evidence import ROOT, sha256, source_files

TESTS = [
    'test_pairing_r52', 'test_pairing_r52_wide', 'test_pairing', 'test_pairing_context', 'test_verify',
    'test_subgroup1', 'test_pmul1', 'test_hash1', 'test_frontend1_compat',
    'test_frontend1_vms', 'test_vms8', 'test_frontend2_vms',
    'test_frontend4_vms', 'test_backend_native', 'test_aggregate_projective',
]
FORBIDDEN = re.compile(r'vroom|(?:^|_)rns(?:_|\b)|IntRNS|BlsRing', re.I)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--sanitizers', action='store_true')
    ap.add_argument('--sanitizers-only', action='store_true', help='Continue sanitizer validation after the native tests have already passed')
    ap.add_argument('--output-dir', type=Path, help='Result directory; default is results/correctness/<native-profile>')
    ap.add_argument('--go-dir', type=Path, default=ROOT/'build/prysm4', help='Directory containing matching Prysm test builds')
    args = ap.parse_args()
    native = build_library(lambda *a: None, skip=True)
    logdir = args.output_dir or ROOT/'results/correctness'/native['profile_sha256']
    logdir.mkdir(parents=True, exist_ok=True)
    status = dict(scope='correctness only; no benchmarks', tests=[], commands=[])

    def run(cmd, logname, env=None):
        cmd = list(map(str, cmd))
        status['commands'].append(cmd)
        with (logdir/logname).open('w') as log:
            print(shlex.join(cmd), file=log, flush=True)
            subprocess.run(cmd, cwd=ROOT, env=env, stdout=log,
                           stderr=subprocess.STDOUT, check=True)

    status['native_profile_sha256'] = native['profile_sha256']
    status['sources'] = source_files()
    src = Path(native['directory'])
    dest = ROOT/'build/correctness'/native['profile_sha256']
    if not args.sanitizers_only:
        # Keep the verified profile immutable; additional control objects belong
        # to this validation directory, not the content-addressed build cache.
        if dest.exists(): shutil.rmtree(dest)
        shutil.copytree(src, dest)
        params = [key+'='+value for key, value in native['profile']['params'].items()]
        run(['make', '-j2', 'BUILD='+str(dest), *params,
             *[dest/name for name in TESTS], dest/'libavxpos4.a'], 'build-c.log', environment())
        for name in TESTS:
            run([dest/name], name+'.log')
            status['tests'].append(dict(name=name, binary_sha256=sha256(dest/name), passed=True))
            print('PASS '+name, flush=True)

        artifacts = [dest/'libavxpos4.a', dest/'libavxpos4_vms8.a', ROOT/'build/go/libavxpos4_vms8.a']
        status['archive_audit'] = {}
        for path in artifacts:
            members = subprocess.check_output(['ar', 't', path], text=True)
            symbols = subprocess.check_output(['nm', '-C', path], text=True, stderr=subprocess.DEVNULL)
            assert not FORBIDDEN.search(members) and not FORBIDDEN.search(symbols), path
            status['archive_audit'][str(path.relative_to(ROOT))] = dict(sha256=sha256(path), members=len(members.splitlines()), donor_symbols=False)

        binary = args.go_dir/'prysm-blst-trace.test'
        record = json.loads((binary.parent/'build-prysm-trace.json').read_text())
        assert record['native_profile_sha256'] == native['profile_sha256']
        assert record['binary_sha256'] == sha256(binary)
        env = environment()
        env.update(PRYSM_BLS_BACKEND='opt', GOMAXPROCS='4')
        run([binary, '-test.run=^TestOpt', '-test.count=1', '-test.v'], 'go-opt.log', env)
        symbols = subprocess.check_output(['nm', '-C', binary], text=True, stderr=subprocess.DEVNULL)
        needed = subprocess.check_output(['readelf', '-d', binary], text=True)
        assert not FORBIDDEN.search(symbols)
        assert 'libgmp' not in needed
        # Existing Prysm Herumi/MCL tests independently link libstdc++; this is
        # not a dependency of the new native archive or the opt cgo bridge.
        status['go_trace'] = dict(passed=True, binary_sha256=sha256(binary), dynamic_dependencies=needed)
        print('PASS Prysm OPT contracts, differential rejection and lifecycle tests', flush=True)

    else:
        assert sha256(dest/'libavxpos4_vms8.a') == sha256(src/'libavxpos4_vms8.a')

    if args.sanitizers or args.sanitizers_only:
        san = dest/'sanitized'
        san.mkdir(exist_ok=True)
        cc = native['profile']['params']['CC']
        ref = Path(native['profile']['params']['BLST_ROOT'])
        flags = shlex.split(native['profile']['params']['CFLAGS'].replace('-O3', '-O1'))
        flags += ['-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        includes = ['-Iinclude', '-isystem', str(ref/'bindings')]
        units = ['pairing', 'pairing_r52_tower', 'pairing_r52_layout', 'pairing_r52_finalexp', 'pairing_r52_miller',
                 'pairing_r52_wide2', 'pairing_r52_wide4', 'pairing_r52_wide8', 'pairing_r52_schedule',
                 'aggregate_r52', 'subgroup1', 'pmul1_boundary', 'frontend1_compat', 'vms8_route']
        objects = []
        for unit in units:
            out = san/(unit+'.o')
            extra = ['-I'+str(ref/'src'), '-w'] if unit == 'vms8_route' else []
            run([cc, *includes, *flags, *extra, '-c', ROOT/'src'/(unit+'.c'), '-o', out], 'asan-build-'+unit+'.log')
            objects.append(out)
        archive = san/'libavxpos4_vms8.a'
        shutil.copy2(src/'libavxpos4_vms8.a', archive)
        run(['ar', 'rcs', archive, *objects], 'asan-archive.log')
        env = os.environ.copy()
        env.update(ASAN_OPTIONS='detect_leaks=1:halt_on_error=1:abort_on_error=1',
                   UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
        tested = ['test_pairing_r52', 'test_pairing_r52_wide', 'test_pairing', 'test_pairing_context', 'test_verify',
                  'test_subgroup1', 'test_pmul1', 'test_frontend1_compat', 'test_aggregate_projective', 'test_vms8']
        for name in tested:
            extra = [dest/'vms8_prefrontend1_route.o'] if name == 'test_frontend1_compat' else []
            if name == 'test_pairing': extra += ['-Wl,--wrap='+name for name in (
                'r52_miller_narrow', 'r52_fp12_final_exp', 'r52_miller_2', 'r52_miller_4',
                'r52_miller_8', 'miller_loop_mav_scheduled_vec', 'blst_fp12_mul',
                'r52_fp12_cyclo_sqr', 'r52_fp12_cyclo_sqr_n', 'blst_fp2_inverse')]
            if name == 'test_verify': extra += [dest/'artifact/verify_bridge.o', '-Wl,--wrap=avxpos4_g1_8_add', '-Wl,--wrap=avxpos4_single_pairing_is_one',
                '-Wl,--wrap=r52_miller_2_unmerged', '-Wl,--wrap=r52_miller_1_fused', '-Wl,--wrap=r52_miller_narrow']
            if name == 'test_vms8': extra += ['-Wl,--wrap='+name for name in (
                'avxpos4_p2s_uncompress_batch8_v8x', 'avxpos4_p1_affines_groupcheck_batch8', 'avxpos4_p2_affines_groupcheck_batch8',
                'avxpos4_hash_to_g2_8x', 'avxpos4_p1_affine_pmul8', 'avxpos4_p2_affine_pmul8', 'avxpos4_miller_loop_n',
                'avxpos4_miller_loop_1', 'avxpos4_fp12_finalverify', 'avxpos4_r52_g2_uncompress8', 'avxpos4_r52_g1_jac8_subgroup',
                'avxpos4_r52_g1_pmul8', 'avxpos4_r52_g2_jac8_subgroup', 'avxpos4_r52_g2_pmul8')]
            if name == 'test_aggregate_projective': extra += ['-Wl,--wrap=malloc', '-Wl,--wrap=blst_fp_inverse']
            run([cc, *includes, *flags, ROOT/'tests'/(name+'.c'), *extra, archive,
                 ref/'libblst.a', '-lgmp', '-pthread', '-Wl,--gc-sections', '-o', san/name], 'asan-build-'+name+'.log')
            run([san/name], 'asan-'+name+'.log', env)
            print('PASS ASan/UBSan '+name, flush=True)
        status['sanitizers'] = dict(passed=True, instrumented_units=units, tests=tested,
            excluded='Inherited arithmetic/assembly, BLST, unchanged R52 kernels and historical control routes are uninstrumented.')

    assert build_library(lambda *a: None, skip=True) == native
    status['state'] = 'passed'
    (logdir/('sanitizers.json' if args.sanitizers_only else 'validation.json')).write_text(json.dumps(status, indent=2)+'\n')


if __name__ == '__main__':
    main()
