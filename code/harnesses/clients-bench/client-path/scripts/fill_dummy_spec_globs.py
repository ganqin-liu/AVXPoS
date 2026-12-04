#!/usr/bin/env python3
"""For every consensus-spec-tests glob used by #[test_resources] in the given Grandine crate
sources, create an EMPTY dummy directory under ROOT if the glob matches nothing there.

`test_generator::test_resources` aborts compilation when a glob matches nothing; the dummy-generated
test functions are never executed (the runs use a name filter that selects only real fixtures).
Usage: fill_dummy_spec_globs.py ROOT SRC_DIR [SRC_DIR...]
ROOT is the directory that the grandine tree's `consensus-spec-tests` resolves to.
"""
import glob
import os
import re
import sys

root = sys.argv[1]
patterns = set()
for src in sys.argv[2:]:
    for dirpath, _, files in os.walk(src):
        for name in files:
            if name.endswith(".rs"):
                text = open(os.path.join(dirpath, name), encoding="utf-8").read()
                patterns.update(re.findall(r'"consensus-spec-tests/([^"]+)"', text))

created = 0
for pattern in sorted(patterns):
    if glob.glob(os.path.join(root, pattern)):
        continue
    dummy = "/".join(part.replace("*", "_dummy") for part in pattern.split("/"))
    os.makedirs(os.path.join(root, dummy), exist_ok=True)
    created += 1
print(f"globs={len(patterns)} dummy_dirs_created={created}")
