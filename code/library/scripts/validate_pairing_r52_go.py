#!/usr/bin/env python3
"""Correctness-only race/production validation after the R52 native tests.

Run build_prysm4.py --trace and validate_avxpos4.py --sanitizers first.
This runner records exact selected test names and never starts benchmarks/nodes.
"""
import argparse
import json
from pathlib import Path
import re
import shlex
import subprocess
import sys

from build_prysm4 import build_library, environment
from evidence import ROOT, sha256
from validate_avxpos4 import FORBIDDEN


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--go-dir', type=Path, default=ROOT/'build/prysm4-r52-stage2')
    ap.add_argument('--output-dir', type=Path, default=ROOT/'results/r52-pairing-stage2')
    args = ap.parse_args()
    go_dir = args.go_dir.resolve()
    output = args.output_dir.resolve()
    output.mkdir(parents=True, exist_ok=True)
    native = build_library(lambda *a: None, skip=True)
    prior = json.loads((output/'validation.json').read_text())
    assert prior['native_profile_sha256'] == native['profile_sha256']
    assert prior['state'] == 'passed'
    status = dict(scope='correctness only; no benchmarks or node runs',
                  native_profile_sha256=native['profile_sha256'], commands=[],
                  runner_sha256=sha256(__file__), tests={}, audit={})

    def run(cmd, name, env=None):
        cmd = list(map(str, cmd))
        status['commands'].append(cmd)
        with (output/name).open('w') as log:
            print(shlex.join(cmd), file=log, flush=True)
            subprocess.run(cmd, cwd=ROOT, env=env, stdout=log,
                           stderr=subprocess.STDOUT, check=True)

    try:
        for mode in ('race', 'production'):
            run([sys.executable, ROOT/'scripts/build_prysm4.py',
                 *(['--race'] if mode == 'race' else []), '--skip-library',
                 '--output-dir', go_dir], 'build-go-'+mode+'.log')
            binary = go_dir/('prysm-blst-'+mode+'.test')
            record = json.loads((go_dir/('build-prysm-'+mode+'.json')).read_text())
            assert record['native_profile_sha256'] == native['profile_sha256']
            assert record['binary_sha256'] == sha256(binary)
            env = environment(race=mode == 'race')
            env.update(PRYSM_BLS_BACKEND='opt', GOMAXPROCS='4')
            names = subprocess.check_output([binary, '-test.list=^Test'], env=env, text=True).splitlines()
            names = [n for n in names if re.fullmatch(r'Test\w+', n)]
            if mode == 'race':
                names = [n for n in names if n.startswith('TestOpt')]
            else:
                names = [n for n in names if n != 'TestBackendFinalCold' and not n.startswith('TestBeaconNode')]
            assert names
            pattern = '^('+'|'.join(names)+')$'
            logname = 'go-'+mode+'.log'
            run([binary, '-test.run='+pattern, '-test.count=1', '-test.v'], logname, env)
            logtext = (output/logname).read_text()
            passed = re.findall(r'^--- PASS: (Test\w+) ', logtext, re.M)
            skipped = re.findall(r'^--- SKIP: (Test\w+) ', logtext, re.M)
            assert set(passed+skipped) == set(names)
            status['tests'][mode] = dict(selected=names, passed=passed, skipped=skipped,
                binary_sha256=sha256(binary), log_sha256=sha256(output/logname),
                build=record, environment={k: env[k] for k in ('GOEXPERIMENT','PRYSM_BLS_BACKEND','GOMAXPROCS')})
            print(f'PASS {mode}: {len(passed)} test functions; {len(skipped)} expected skips', flush=True)

        archive = ROOT/'build/go/libavxpos4_vms8.a'
        unresolved = subprocess.check_output(['nm', '-u', '-C', archive], text=True)
        assert not re.search(r'__gmp|__cxa|std::|operator new|operator delete|__gxx', unresolved)
        for mode in ('trace', 'race', 'production'):
            binary = go_dir/('prysm-blst-'+mode+'.test')
            record = json.loads((go_dir/('build-prysm-'+mode+'.json')).read_text())
            assert record['native_profile_sha256'] == native['profile_sha256']
            assert record['binary_sha256'] == sha256(binary)
            symbols = subprocess.check_output(['nm', '-C', binary], text=True)
            needed = subprocess.check_output(['readelf', '-d', binary], text=True)
            assert not FORBIDDEN.search(symbols) and 'libgmp' not in needed
            for name in ('r52_miller_narrow', 'r52_miller_2', 'r52_miller_4', 'r52_miller_8',
                         'r52_miller_scheduled', 'r52_fp12_final_exp', 'r52_fp12_inv'):
                assert re.search(r'\b'+name+r'$', symbols, re.M), name
            status['audit'][mode] = dict(binary_sha256=sha256(binary),
                new_r52_core_present=True, removed_donor_symbols=False, dynamic_dependencies=needed)
        assert build_library(lambda *a: None, skip=True) == native
        status['archive_sha256'] = sha256(archive)
        status['state'] = 'passed'
    except Exception as error:
        status.update(state='failed', error=str(error))
        raise
    finally:
        (output/'go-validation.json').write_text(json.dumps(status, indent=2)+'\n')


if __name__ == '__main__':
    main()
