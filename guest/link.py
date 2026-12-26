"""Build exact RX and RW page ranges for the small network policy service."""
from pathlib import Path
import struct
d=Path(__file__).resolve().parent.parent/'build'
data=(d/'policy.elf').read_bytes()
assert data[:6]==b'\x7fELF\2\1' and struct.unpack_from('<H',data,18)[0]==183
entry,ph=struct.unpack_from('<QQ',data,24)
step,n=struct.unpack_from('<HH',data,54)
assert n==2 and entry==(3<<39)
out=['.section .rodata,"a"', '.balign 4096','.global net_image,net_initial,net_end','net_image:']
for i in range(n):
    kind,flags,start,addr,phys,num,size,align=struct.unpack_from('<IIQQQQQQ',data,ph+i*step)
    assert kind==1 and flags==[5,6][i] and addr==entry and 0<num<=size<=4096 and start+num<=len(data)
    out.append(f'.incbin "build/policy.elf",{start},{num}')
    if i==0:out+=['.balign 4096','net_initial:']
    entry+=4096
out+=['net_end:']
(d/'filter.S').write_text('\n'.join(out)+'\n')
