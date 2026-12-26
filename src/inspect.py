"""Structural checks for privileged link inputs, including every embedded service."""
import re,struct
from pathlib import Path
d=Path(__file__).resolve().parent.parent/'build'
payload={'desktop-image.o','storage-image.o','images.o','filter.o'}
permitted=payload|{'entry.S.o','kernel.c.o','memory.c.o','hyp.S.o'}
seen=set()
for line in (d/'kernel.map').read_text().splitlines():
    if '.o:(' not in line:continue
    match=re.search(r'/([^/]+\.o):\(([^)]*)\)',line)
    if not match:raise ValueError('Unrecognised compiler input')
    name,section=match.groups()
    if name not in permitted or (name in payload and section!='.rodata'):
        raise ValueError('Unexpected privileged input '+name+': '+section)
    seen.add(name)
if seen!=permitted:raise ValueError('Unexpected privileged link')
for name in ('desktop.elf','storage/desktop.elf','policy.elf'):
    data=(d/name).read_bytes()
    if data[:6]!=b'\x7fELF\x02\x01' or struct.unpack_from('<H',data,18)[0]!=183:raise ValueError(name)
    entry,off=struct.unpack_from('<QQ',data,24)
    step,count=struct.unpack_from('<HH',data,54)
    if entry!=3<<39 or count!=2:raise ValueError(name)
    for i in range(count):
        kind,flags,start,va,_,length,size,_=struct.unpack_from('<IIQQQQQQ',data,off+step*i)
        if kind!=1 or flags!=[5,6][i] or va!=entry or not 0<length<=size or start+length>len(data):
            raise ValueError(name)
        if (i==0 and size>4<<20) or (i==1 and size>12<<20):raise ValueError('EL0 memory budget')
        entry=(entry+size+4095)&~4095
if not 1024<(d/'worker.bin').stat().st_size<=131072:raise ValueError('Worker image size')
print('PASS  ARM64 service images, RX/RW segments and permitted supervisor link inputs')
