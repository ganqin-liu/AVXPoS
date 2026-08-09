# Result Summaries

This directory contains the concise measurement summaries referenced by the
artifact documentation. Results are grouped by the machine on which they were
collected:

- `amd-ryzen-9-9950x3d/`: checkpoint backfill, transient recovery, and invalid
  batch failure-path measurements on the primary AMD platform.
- `intel-core-i3-1005g1/`: Prysm main-path measurements and the turbo-enabled
  sensitivity experiment on Intel Ice Lake.

The Lighthouse feasibility measurements remain beside their integration in
`integrations/lighthouse/`. Generated benchmark logs, JSONL traces, binaries,
and analysis output are not versioned; the documented scripts regenerate them
under ignored output directories.
