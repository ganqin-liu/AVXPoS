#!/usr/bin/env python3
"""Linux release-binary downloads by CPU architecture for Prysm and Lighthouse (last ten GitHub releases each).

A proxy for how many beacon-node hosts are x86-64 versus arm64: GitHub release assets only (Docker pulls and
distribution packages are not counted), and an x86-64 host does not necessarily have AVX-512 IFMA.

  python3 hardware_reach.py                      # fetch from the GitHub API, write snapshot.json, print the table
  python3 hardware_reach.py --from snapshot.json # recompute the table from a saved snapshot
"""
import json
import re
import sys
import urllib.request

REPOS = ['OffchainLabs/prysm', 'sigp/lighthouse']
SKIP = ('.sha256', '.sig', '.asc', '.sha256sum')


def arch(name):
    n = name.lower()
    if 'linux' not in n or n.endswith(SKIP): return None
    if re.search(r'arm64|aarch64', n): return 'arm64'
    if re.search(r'amd64|x86_64', n): return 'x86-64'
    return None


def fetch():
    snap = {}
    for repo in REPOS:
        req = urllib.request.Request(f'https://api.github.com/repos/{repo}/releases?per_page=10',
                                     headers={'Accept': 'application/vnd.github+json', 'User-Agent': 'hardware-reach-script'})
        rel = json.load(urllib.request.urlopen(req, timeout=30))
        snap[repo] = [{'tag': r['tag_name'], 'published': r['published_at'],
                       'assets': [{'name': a['name'], 'downloads': a['download_count']} for a in r.get('assets', [])]}
                      for r in rel]
    return snap


def table(snap):
    out = ['| client | releases | Linux x86-64 downloads | Linux arm64 downloads | arm64 share | arm64 share per release |',
           '|---|---|---:|---:|---:|---|']
    for repo, rels in snap.items():
        tot = {'x86-64': 0, 'arm64': 0}; per = []
        for r in rels:
            c = {'x86-64': 0, 'arm64': 0}
            for a in r['assets']:
                k = arch(a['name'])
                if k: c[k] += a['downloads']
            for k in c: tot[k] += c[k]
            if sum(c.values()): per.append(f"{100 * c['arm64'] / sum(c.values()):.1f}")
        span = f"{rels[-1]['tag']} .. {rels[0]['tag']} ({rels[-1]['published'][:10]} .. {rels[0]['published'][:10]})"
        share = 100 * tot['arm64'] / (tot['arm64'] + tot['x86-64'])
        out.append(f"| {repo} | {span} | {tot['x86-64']:,} | {tot['arm64']:,} | {share:.1f}% | {' '.join(per)} % |")
    return '\n'.join(out)


if __name__ == '__main__':
    if '--from' in sys.argv:
        snap = json.load(open(sys.argv[sys.argv.index('--from') + 1]))
    else:
        snap = fetch()
        json.dump(snap, open('snapshot.json', 'w'), indent=1)
    print(table(snap))
