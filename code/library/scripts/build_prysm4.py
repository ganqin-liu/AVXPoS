#!/usr/bin/env python3
"""Build isolated Prysm with a verified native profile and portable Go/BLST."""
import argparse
import hashlib
import json
import os
import shlex
import shutil
import subprocess
import tempfile
import time
from pathlib import Path
from evidence import ROOT, sha256

BASE = ROOT / 'build/prysm4'
PRYSM = ROOT / 'integration/prysm'
GO_NATIVE = ROOT / 'build/go'
GCC = '/opt/gcc-13.3/bin/gcc'
ARTIFACT = Path(__import__('os').path.expandvars('$ARTIFACT'))
ISA = '-march=x86-64 -mtune=native -mavx2 -mbmi2 -madx -mavx512f -mavx512dq -mavx512bw -mavx512vl -mavx512ifma -fwrapv -fomit-frame-pointer -ffunction-sections -fdata-sections -fPIC'
CFLAGS = '-O3 -std=c11 -Wall -Wextra -Werror ' + ISA


def environment(race=False):
    env = os.environ.copy()
    for key in list(env):
        if key.startswith(('CGO_', 'GO', 'MAKE')) or key in ('MFLAGS', 'CFLAGS', 'CPPFLAGS', 'CXXFLAGS', 'LDFLAGS', 'LDLIBS', 'LD_PRELOAD', 'LD_LIBRARY_PATH', 'CPATH', 'C_INCLUDE_PATH', 'CPLUS_INCLUDE_PATH', 'LIBRARY_PATH', 'COMPILER_PATH', 'GCC_EXEC_PREFIX'):
            env.pop(key, None)
    env.update(PATH='/usr/local/go/bin:/opt/gcc-13.3/bin:/usr/bin:/bin',
               GOTOOLCHAIN='local', GOENV='off', GOFLAGS='', GOAMD64='v1',
               GOOS='linux', GOARCH='amd64', GOEXPERIMENT='cgocheck2' if race else '',
               CGO_ENABLED='1', CC=GCC, CGO_CFLAGS='-O2 -g -D__BLST_PORTABLE__',
               CGO_CFLAGS_ALLOW='(-m(bmi2|adx|avx512(f|dq|bw|vl|ifma))|-mtune=native|-z|noexecstack|-fwrapv)')
    return env


def native_profile():
    params = dict(CC=GCC, AR='/usr/bin/ar', PYTHON='/usr/bin/python3',
        CPPFLAGS='-Iinclude', CFLAGS=CFLAGS,
        SIMD_FLAGS='-mavx512f -mavx512dq -mavx512vl -mavx512ifma',
        NATIVE_FLAGS=ISA, BLST_ROOT=str(ARTIFACT), ARTIFACT_ROOT=str(ARTIFACT))
    paths = {ROOT/'Makefile', Path(__file__).resolve(), ROOT/'reference/r48_pairing_layout.json'}
    paths.update((ROOT/'scripts').glob('gen_*.py'))
    for directory in (ROOT/'src', ROOT/'include', ARTIFACT/'src', ARTIFACT/'src_blst', ARTIFACT/'bindings'):
        paths.update(p for p in directory.rglob('*') if p.is_file())
    sources = {str(p): sha256(p) for p in sorted(paths)}
    # Fingerprint the compiler body and assembler, not just the driver.
    cc1 = subprocess.check_output([GCC, '-print-prog-name=cc1'], text=True, env=environment()).strip()
    assembler = subprocess.check_output([GCC, '-print-prog-name=as'], text=True, env=environment()).strip()
    assembler = shutil.which(assembler, path=environment()['PATH']) or assembler
    compilers = {}
    for name in (GCC, cc1, assembler, '/usr/bin/ar'):
        p = Path(name)
        if not p.is_file(): raise RuntimeError('required compiler component missing: '+name)
        compilers[name] = sha256(p)
    cpu = [line for line in Path('/proc/cpuinfo').read_text().splitlines()
           if line.startswith(('vendor_id', 'cpu family', 'model\t', 'model name', 'stepping', 'flags'))]
    profile = dict(params=params, sources=sources, compilers=compilers, tuning_cpu=sorted(set(cpu)))
    digest = hashlib.sha256(json.dumps(profile, sort_keys=True).encode()).hexdigest()
    return profile, digest


def atomic_json(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, name = tempfile.mkstemp(dir=path.parent, prefix=path.name+'.tmp-')
    with os.fdopen(fd, 'w') as stream: json.dump(value, stream, indent=2); stream.write('\n')
    os.replace(name, path)


def checked_record(path, profile, digest):
    try:
        record = json.loads(path.read_text())
        if record['profile_sha256'] != digest or record['profile'] != profile: return None
        artifacts = record['artifacts']
        directory = Path(record['directory'])
        actual = {str(p) for p in directory.rglob('*.o')}
        actual.add(str(directory/'libavxpos4_vms8.a'))
        if set(artifacts) != actual: return None
        if any(not Path(p).is_file() or sha256(p) != h for p, h in artifacts.items()): return None
        return record
    except (OSError, ValueError, KeyError, TypeError):
        return None


def build_library(run, skip=False):
    profile, digest = native_profile()
    directory = GO_NATIVE/'profiles'/digest
    stamp = directory/'profile.json'
    record = checked_record(stamp, profile, digest)
    published = GO_NATIVE/'native-profile.json'
    archive = GO_NATIVE/'libavxpos4_vms8.a'
    if skip:
        try: same = json.loads(published.read_text()) == record
        except (OSError, ValueError): same = False
        if not record or not same or not archive.is_file() or sha256(archive) != record['artifacts'][str(directory/'libavxpos4_vms8.a')]:
            raise RuntimeError('--skip-library rejected: missing, stale or mismatched native profile; run without --skip-library')
        return record
    if not record:
        # Preserve invalid/interrupted cache entries as evidence; do not reuse
        # objects whose producing configuration cannot be established.
        if directory.exists(): directory.rename(directory.with_name(digest+'.invalid-'+str(time.time_ns())))
        directory.mkdir(parents=True)
        params = [key+'='+value for key, value in profile['params'].items()]
        run(['make', '-j2', 'BUILD='+str(directory), *params, str(directory/'libavxpos4_vms8.a')], ROOT, environment())
        current, current_digest = native_profile()
        if current_digest != digest or current != profile: raise RuntimeError('native sources/configuration changed during build')
        artifacts = {str(p): sha256(p) for p in sorted(directory.rglob('*.o'))}
        artifacts[str(directory/'libavxpos4_vms8.a')] = sha256(directory/'libavxpos4_vms8.a')
        record = dict(profile_sha256=digest, profile=profile, directory=str(directory), artifacts=artifacts)
        atomic_json(stamp, record)
    GO_NATIVE.mkdir(parents=True, exist_ok=True)
    fd, name = tempfile.mkstemp(dir=GO_NATIVE, prefix='libavxpos4_vms8.a.tmp-'); os.close(fd)
    shutil.copy2(directory/'libavxpos4_vms8.a', name); os.replace(name, archive)
    atomic_json(published, record)
    return record


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    for option in ('trace', 'race', 'beacon', 'skip-library', 'library-only'): ap.add_argument('--'+option, action='store_true')
    ap.add_argument('--output-dir', type=Path, default=BASE)
    args = ap.parse_args()
    if args.beacon and (args.trace or args.race): ap.error('--beacon cannot combine with --trace/--race')
    base = args.output_dir.resolve(); base.mkdir(parents=True, exist_ok=True)
    tag = 'library' if args.library_only else 'beacon' if args.beacon else 'race' if args.race else 'trace' if args.trace else 'production'
    out = base/('prysm-beacon-chain-opt' if args.beacon else 'prysm-blst-'+tag+'.test')
    commands = []; env = environment(args.race)
    with (base/('build-prysm-'+tag+'.log')).open('w') as log:
        def run(cmd, cwd, env=None):
            cmd = list(map(str, cmd)); commands.append(cmd); print(shlex.join(cmd), file=log, flush=True)
            subprocess.run(cmd, cwd=cwd, env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
        native = build_library(run, args.skip_library)
        if args.library_only:
            print('PASS native archive and profile', native['profile_sha256']); return
        digest = sha256(GO_NATIVE/'libavxpos4_vms8.a')
        linkflags = '-linkmode=external -extldflags=-Wl,--defsym,avxpos4_archive_'+digest+'=0'
        if args.beacon: run(['go', 'build', '-ldflags='+linkflags, '-o', out, './cmd/beacon-chain'], PRYSM, env)
        else: run(['go', 'test', *(['-race'] if args.race else []), *(['-tags', 'opttest'] if args.trace or args.race else []), '-ldflags='+linkflags, '-c', '-o', out, './crypto/bls/blst'], PRYSM, env)
        symbols = subprocess.check_output(['nm', '--defined-only', str(out)], text=True)
        if 'avxpos4_archive_'+digest not in symbols: raise RuntimeError('archive link marker missing')
        after = build_library(run, True)
        if after != native or sha256(GO_NATIVE/'libavxpos4_vms8.a') != digest:
            raise RuntimeError('native profile/archive changed during Go linking')
    record = dict(profile=tag, commands=commands, go_native_isa=ISA,
        native_profile_sha256=native['profile_sha256'], native_profile=str(GO_NATIVE/'native-profile.json'),
        environment={k: env[k] for k in ('PATH', 'GOTOOLCHAIN', 'GOENV', 'GOFLAGS', 'GOAMD64', 'GOOS', 'GOARCH', 'GOEXPERIMENT', 'CGO_ENABLED', 'CC', 'CGO_CFLAGS', 'CGO_CFLAGS_ALLOW')},
        binary=str(out), binary_sha256=sha256(out), native_archive_sha256=digest)
    if args.beacon:
        record['version'] = subprocess.check_output([str(out), '--version'], text=True, env=env)
        (base/'beacon-chain-version.log').write_text(record['version'])
    atomic_json(base/('build-prysm-'+tag+'.json'), record)
    print('PASS Go '+tag+' ELF (verified native profile; portable Go and BLST)', flush=True)

if __name__ == '__main__': main()
