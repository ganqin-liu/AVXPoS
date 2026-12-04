#!/usr/bin/env python3
"""Medians and speedups of the Lighthouse / Grandine signature-set benchmarks (Sec. 7, other clients).

Usage: python3 summarize_clients.py <results/other-clients>
Input: <client>/<backend>-signers<k>-run<r>.csv written by the clients' benchmarks (backend = blst or avxpos),
columns backend,batch_size,signers_per_set,iterations,total_ms,ns_per_batch,ns_per_signature.
Output: one Markdown table per client and signer count: median ms per batch over the five runs and blst/AVXPoS.
"""
import csv
import glob
import os
import statistics
import sys

root = sys.argv[1] if len(sys.argv) > 1 else '.'
for client in ('lighthouse', 'grandine'):
    for signers in (1, 16):
        med = {}
        for backend in ('blst', 'avxpos'):
            per = {}
            for f in sorted(glob.glob(os.path.join(root, client, f'{backend}-signers{signers}-run*.csv'))):
                for r in csv.DictReader(open(f)):
                    per.setdefault(int(r['batch_size']), []).append(float(r['ns_per_batch']) / 1e6)
            med[backend] = {n: (statistics.median(v), len(v)) for n, v in per.items()}
        sizes = sorted(set(med['blst']) & set(med['avxpos']))
        if not sizes:
            continue
        print(f'\n### {client}, {signers} signer(s) per set (median of runs, ms per batch)\n')
        print('| sets | blst | AVXPoS | blst / AVXPoS | runs |')
        print('|---:|---:|---:|---:|---:|')
        for n in sizes:
            b, nb = med['blst'][n]
            a, na = med['avxpos'][n]
            print(f'| {n} | {b:.3f} | {a:.3f} | {b / a:.2f}x | {min(nb, na)} |')
