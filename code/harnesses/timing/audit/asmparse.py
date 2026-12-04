#!/usr/bin/env python3
"""Parse `objdump -d -r -Mintel -w` output of a static archive into per-function records."""
import re, sys, json, collections

FUNC_RE = re.compile(r'^([0-9a-f]+) <(.+)>:$')
OBJ_RE = re.compile(r'^(\S+\.o):\s+file format')
INSN_RE = re.compile(r'^\s+([0-9a-f]+):\t(\S+)\s*(.*)$')
BRANCH_RE = re.compile(r'^(j[a-z]+|loop[a-z]*|jrcxz|cmov[a-z]+|set[a-z]+)$')
RELOC_RE = re.compile(r'R_X86_64_(PLT32|PC32|GOTPCREL\S*|32S?|64)\s+(\S+)')
IDX_RE = re.compile(r'\[([^\]]*[a-z0-9]+\*[1248][^\]]*)\]')


def parse(path):
    funcs = collections.OrderedDict()
    obj = None; cur = None
    with open(path, errors='replace') as fh:
        for line in fh:
            line = line.rstrip('\n')
            m = OBJ_RE.match(line)
            if m:
                obj = m.group(1); cur = None; continue
            m = FUNC_RE.match(line)
            if m:
                key = obj + ':' + m.group(2)
                cur = funcs.setdefault(key, dict(obj=obj, name=m.group(2), insns=[]))
                continue
            if line.startswith('Disassembly of section'):
                cur = None; continue
            if cur is None:
                continue
            m = INSN_RE.match(line)
            if not m:
                continue
            off, mnem, rest = m.groups()
            # strip prefixes like 'notrack', 'bnd', 'rep'
            if mnem in ('notrack', 'bnd', 'rep', 'repz', 'repnz', 'lock', 'data16', 'cs', 'ds'):
                parts = rest.split(None, 1)
                if parts:
                    mnem = parts[0]; rest = parts[1] if len(parts) > 1 else ''
            reloc = None
            rm = RELOC_RE.search(rest)
            if rm:
                reloc = rm.group(2)
            ops = rest.split('#')[0].split('\t')[0].strip()
            cur['insns'].append(dict(off=off, mnem=mnem, ops=ops, reloc=reloc, text=(mnem + ' ' + rest).strip()))
    return funcs


def norm_target(sym):
    if sym is None:
        return None
    return re.sub(r'[-+]0x[0-9a-f]+$', '', sym)


def summarize(f):
    br = [i for i in f['insns'] if BRANCH_RE.match(i['mnem'])]
    cond = [i for i in br if i['mnem'].startswith('j') and i['mnem'] != 'jmp']
    jmp = [i for i in br if i['mnem'] == 'jmp']
    sel = [i for i in br if i['mnem'].startswith(('cmov', 'set'))]
    calls = [norm_target(i['reloc']) for i in f['insns'] if i['mnem'] == 'call' and i['reloc']]
    tailjmps = [norm_target(i['reloc']) for i in f['insns'] if i['mnem'] == 'jmp' and i['reloc']]
    indirect = [i for i in f['insns'] if i['mnem'] in ('call', 'jmp') and not i['reloc'] and not re.match(r'^[0-9a-f]+ <', i['ops'])]
    idx = [i for i in f['insns'] if IDX_RE.search(i['ops']) and not i['mnem'].startswith(('lea','nop')) and 'rip' not in i['ops']]
    return dict(n_insns=len(f['insns']), n_branchlike=len(br), n_cond=len(cond), n_jmp=len(jmp),
                n_select=len(sel), calls=calls + tailjmps, indirect=[i['text'] for i in indirect],
                n_indexed_mem=len(idx), branches=br, indexed=idx)


if __name__ == '__main__':
    funcs = parse(sys.argv[1])
    print(len(funcs), 'functions')
