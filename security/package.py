"""Extract two explicitly sized loadable segments, never an ELF loader in the kernel."""
import struct, sys, hashlib
from pathlib import Path
build=Path(sys.argv[1])
raw=(build/'desktop.elf').read_bytes()
assert raw[:6]==b"\x7fELF\x02\x01"
entry,ph=struct.unpack_from("<QQ",raw,24)
length,count=struct.unpack_from("<HH",raw,54)
assert count==2 and entry==3<<39
storage=len(sys.argv)>2
assembly=['.section .rodata','.balign 4096','.global ui_image,ui_initial,ui_end','ui_image:']
for i in range(count):
    t,flags,start,addr,phys,n,size,align=struct.unpack_from("<IIQQQQQQ",raw,ph+length*i)
    assert t==1 and flags==[5,6][i] and addr==entry and 0<n<=size<=16<<20
    assert start+n<=len(raw) and entry+size<=(3<<39)+(16<<20)
    if not i:
        assert size==n
        entry+=((n+4095)//4096)*4096
    assembly.append(f'.incbin "{build}/desktop.elf",{start},{n}')
    if not i:assembly+=['.balign 4096','ui_initial:']
    print('Storage' if storage else 'Desktop', 'RX' if not i else 'RW',n,size)
assembly+=['ui_end:', '.section .note.GNU-stack,"",@progbits']
output="// "+hashlib.sha256(raw).hexdigest()+"\n"+"\n".join(assembly)+"\n"
if storage:output=output.replace("ui_","fs_")
(build/'desktop-image.S').write_text(output)
