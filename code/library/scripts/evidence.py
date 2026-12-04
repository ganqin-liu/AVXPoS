"""Content fingerprints used to prevent stale validation/measurement status."""
import hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def source_files():
    paths = set(ROOT.glob("include/*.h")) | set(ROOT.glob("src/**/*.c"))
    paths |= set(ROOT.glob("src/**/*.h"))
    paths |= set(ROOT.glob("src/**/*.cpp")) | set(ROOT.glob("src/**/*.hpp"))
    paths |= set(ROOT.glob("third_party/blst/LICENSE"))
    paths |= set(ROOT.glob("docs/backend-reference-lock.json"))
    paths |= set(ROOT.glob("reference/r48_pairing_layout.json"))
    paths |= set(ROOT.glob("tests/*.c")) | set(ROOT.glob("bench/*.c"))
    paths |= set(ROOT.glob("tests/*.h")) | set(ROOT.glob("bench/*.h"))
    paths |= set(ROOT.glob("scripts/gen_*.py"))
    paths |= {ROOT / "scripts/evidence.py", ROOT / "scripts/run_bench.py"}
    paths |= {ROOT / "Makefile",
              ROOT / "scripts/check_bounds.py", ROOT / "scripts/field_model.py"}
    paths |= set(ROOT.glob("scripts/check_*_bounds.py"))
    paths |= set(ROOT.glob("experiments/*selection.json"))
    return {str(p.relative_to(ROOT)): sha256(p) for p in sorted(paths)}


def fingerprint():
    import json
    return hashlib.sha256(json.dumps(source_files(), sort_keys=True).encode()).hexdigest()
