#!/usr/bin/env python3
"""Emit the five RFC 9380 J.10.1 G2 random-oracle test vectors."""
import argparse
import json
from evidence import ROOT
from gen_kernels import write

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check",action="store_true");args=parser.parse_args()
    data=json.loads((ROOT/"tests/vectors/rfc9380-g2-ro.json").read_text())
    lines=['/* Generated from tests/vectors/rfc9380-g2-ro.json; RFC 9380 J.10.1. */',
           'static const char rfc_dst[]='+json.dumps(data['dst'])+';',
           'static const struct { const char *msg; const char *fp[16]; } rfc_vectors[] = {']
    for row in data['vectors']:
        fields=sum((row[key] for key in ['u[0]','u[1]','Q0.x','Q0.y','Q1.x','Q1.y','P.x','P.y']),[])
        lines.append('    {'+json.dumps(row['msg'])+', {'+','.join(map(json.dumps,fields))+'}},')
    lines.append('};\n')
    write('tests/hash8_vectors.h','\n'.join(lines),args.check)
    print(('Verified' if args.check else 'Generated')+' five RFC 9380 J.10.1 vectors')
if __name__=='__main__':main()
