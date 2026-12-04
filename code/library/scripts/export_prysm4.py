#!/usr/bin/env python3
"""Audit the read-only references and export the isolated Prysm source delta."""
import argparse, difflib, json
from pathlib import Path
from evidence import ROOT, sha256
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output-dir',type=Path,default=ROOT/'results/prysm4-export')
    args=parser.parse_args()
    baseline=json.loads((ROOT/'integration/prysm-baseline.json').read_text())
    original=Path(baseline['reference']);current=Path(baseline['checkout']);reference=original.parent
    before=baseline['source_files']
    for name,digest in before.items():assert sha256(original/name)==digest,name
    dependency_count=0
    for group in baseline['reference_dependencies'].values():
        for name,digest in group.items():assert sha256(reference/name)==digest,name;dependency_count+=1
    after={str(p.relative_to(current)):sha256(p) for p in sorted(current.rglob('*')) if p.is_file() and not p.is_symlink()}
    changed=[name for name in sorted(set(before)|set(after)) if before.get(name)!=after.get(name)]
    assert changed and all(name.startswith('crypto/bls/blst/') for name in changed),changed
    patch=[]
    for name in changed:
        a=(original/name).read_text().splitlines(keepends=True) if name in before else []
        b=(current/name).read_text().splitlines(keepends=True) if name in after else []
        patch.append(f'diff --git a/{name} b/{name}\n')
        if name not in before:patch.append('new file mode 100644\n')
        patch.extend(difflib.unified_diff(a,b,fromfile='a/'+name if name in before else '/dev/null',tofile='b/'+name if name in after else '/dev/null'))
    target=ROOT/'integration/prysm-opt.patch';target.write_text(''.join(patch))
    record=dict(state='checked',original=str(original),checkout=str(current),original_files_unchanged=len(before),
        original_c_dependencies_unchanged=dependency_count,changed_files={n:dict(before=before.get(n),after=after.get(n)) for n in changed},
        patch=str(target.relative_to(ROOT)),patch_sha256=sha256(target),
        scope='Source delta for the isolated integration/prysm layout. No external production checkout was modified or deployed.')
    (ROOT/'integration/prysm-opt-manifest.json').write_text(json.dumps(record,indent=2)+'\n')
    out=args.output_dir;out.mkdir(parents=True,exist_ok=True)
    (out/'integration-source-control.json').write_text(json.dumps(record,indent=2)+'\n')
    pinned=['src_blst/fields.h','src_blst/vect.h','src_blst/bytes.h','src_blst/ec_ops.h','src_blst/consts.h']
    host=Path(__import__('os').path.expandvars('$HOME/go/pkg/mod/github.com/supranational/blst@v0.3.16'))
    license_copy=ROOT/'third_party/blst/LICENSE';license_copy.parent.mkdir(exist_ok=True)
    license_copy.write_bytes((host/'LICENSE').read_bytes())
    lock=dict(pinned_blst={str(reference/n):sha256(reference/n) for n in pinned},
        host_blst={str(host/n):sha256(host/n) for n in ['bindings/go/blst.go','src/vect.h','src/cpuid.c','build/assembly.S','LICENSE']},
        license=dict(path=str(license_copy.relative_to(ROOT)),sha256=sha256(license_copy),source=str(host/'LICENSE'),
            note='Pinned private headers carry Apache-2.0 SPDX notices; original artifact lacks a root LICENSE. Preserve the Apache-2.0 text from standard host BLST.'),
        go_mod_sha256=sha256(current/'go.mod'),go_sum_sha256=sha256(current/'go.sum'))
    (ROOT/'docs/backend-reference-lock.json').write_text(json.dumps(lock,indent=2)+'\n')
    print(f'PASS reference audit: {len(before)} Prysm files and {dependency_count} C dependencies unchanged; {len(changed)} isolated files in reviewable patch')
if __name__=='__main__':main()
