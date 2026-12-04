#!/usr/bin/env python3
"""Build the fixed-input replay harness against the (copied, path-patched)
AVXPoS 4.0 opt tree: verified native archive via build_prysm4.build_library,
then `go test -c ./beacon-chain/blockchain` and `go build ./cmd/replay-extract`
with the same environment and archive link marker as scripts/build_prysm4.py.

usage: build_replay.py --avxpos4 ROOT --output-dir DIR [--skip-library]
"""
import argparse, json, shlex, subprocess, sys
from pathlib import Path

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--avxpos4', required=True, type=Path)
ap.add_argument('--output-dir', required=True, type=Path)
ap.add_argument('--skip-library', action='store_true')
args = ap.parse_args()
root = args.avxpos4.resolve()
sys.path.insert(0, str(root / 'scripts'))
import build_prysm4 as bp  # noqa: E402  (path-patched copy of the opt build script)
from evidence import sha256  # noqa: E402

out = args.output_dir.resolve(); out.mkdir(parents=True, exist_ok=True)
commands = []
env = bp.environment()
with (out / 'build-replay.log').open('w') as log:
    def run(cmd, cwd, env=None):
        cmd = list(map(str, cmd)); commands.append(cmd); print(shlex.join(cmd), file=log, flush=True)
        subprocess.run(cmd, cwd=cwd, env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
    native = bp.build_library(run, args.skip_library)
    digest = sha256(bp.GO_NATIVE / 'libavxpos4_vms8.a')
    linkflags = '-linkmode=external -extldflags=-Wl,--defsym,avxpos4_archive_' + digest + '=0'
    harness = out / 'prysm-blockchain-replay.test'
    run(['go', 'test', '-tags', 'develop', '-ldflags=' + linkflags, '-c', '-o', harness, './beacon-chain/blockchain'], bp.PRYSM, env)
    extract = out / 'replay-extract'
    run(['go', 'build', '-ldflags=' + linkflags, '-o', extract, './cmd/replay-extract'], bp.PRYSM, env)
    for binary in (harness, extract):
        symbols = subprocess.check_output(['nm', '--defined-only', str(binary)], text=True)
        if 'avxpos4_archive_' + digest not in symbols:
            raise RuntimeError('archive link marker missing in ' + str(binary))
    after = bp.build_library(run, True)
    if after != native or sha256(bp.GO_NATIVE / 'libavxpos4_vms8.a') != digest:
        raise RuntimeError('native profile/archive changed during Go linking')
record = dict(profile='replay', commands=commands, go_native_isa=bp.ISA, native_profile_sha256=native['profile_sha256'],
              native_profile=str(bp.GO_NATIVE / 'native-profile.json'), tuning_cpu=native['profile']['tuning_cpu'],
              environment={k: env[k] for k in ('PATH', 'GOTOOLCHAIN', 'GOENV', 'GOFLAGS', 'GOAMD64', 'GOOS', 'GOARCH', 'GOEXPERIMENT', 'CGO_ENABLED', 'CC', 'CGO_CFLAGS', 'CGO_CFLAGS_ALLOW')},
              harness=str(harness), harness_sha256=sha256(harness), extract=str(extract), extract_sha256=sha256(extract),
              native_archive_sha256=digest)
(out / 'build-replay.json').write_text(json.dumps(record, indent=2) + '\n')
print('PASS replay harness + extractor (verified native profile ' + native['profile_sha256'][:12] + ')')
