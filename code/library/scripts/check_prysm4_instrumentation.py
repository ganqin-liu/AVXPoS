#!/usr/bin/env python3
"""Check the pinned amd64 production profile's empty trace stubs and no probe."""
import struct, subprocess
from pathlib import Path

def check_production(binary):
    binary=Path(binary)
    listing=subprocess.check_output(['nm','-S','--defined-only','--format=posix',str(binary)],text=True)
    assert 'opt_probe' not in listing,'test-only E-prime probe linked'
    assert 'opt_test_' not in listing,'test-only allocation failure hook linked'
    symbols={}
    for line in listing.splitlines():
        words=line.split()
        if len(words)==4:symbols[words[0]]=(words[1],int(words[2],16),int(words[3],16))
    assert 'avxpos4_eprime_add_mont384' in symbols
    assert 'trace' not in symbols,'test-only atomic trace array linked'
    # Empty exported stubs intentionally remain in the production bridge.
    # Read only their few code bytes, without parsing the large Go debug data.
    with binary.open('rb') as f:
        header=f.read(64);assert header[:6]==b'\x7fELF\x02\x01'
        section_offset=struct.unpack_from('<Q',header,40)[0]
        size,count=struct.unpack_from('<HH',header,58)
        sections=[]
        for i in range(count):
            f.seek(section_offset+i*size)
            sections.append(struct.unpack('<IIQQQQIIQQ',f.read(64)))
        for name,expected in [('opt_trace_reset',b'\xc3'),('opt_trace_get',b'\x31\xc0\xc3')]:
            kind,address,length=symbols[name];assert kind in ('T','t') and length==len(expected),(name,length)
            section=next(s for s in sections if s[1]==1 and s[3]<=address and address+length<=s[3]+s[5])
            f.seek(section[4]+address-section[3]);assert f.read(length)==expected,name
    return dict(probe=False,atomic_counter_array=False,trace_stubs='reset: ret; get: xor eax,eax; ret')
