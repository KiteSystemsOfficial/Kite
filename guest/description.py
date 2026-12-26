"""Build the guest's device tree, including the exact ramdisk bounds."""
from pathlib import Path
import struct,subprocess
root=Path(__file__).resolve().parents[1]
data=root/'runtime'
size=(data/'fire.cpio.zst').stat().st_size
kernel=(data/'Image').read_bytes()
if not 0<size<=192<<20 or not 64<len(kernel)<64<<20:raise ValueError("guest size")
if kernel[56:60]!=b'ARM\x64' or struct.unpack_from('<Q',kernel,8)[0]!=0:raise ValueError("guest format")
source=(root/'guest/virt.dts').read_text()
source=source.replace('linux,initrd-end = <0 0x48000000>',f'linux,initrd-end = <0 0x{0x48000000+size:x}>')
source=source.replace('rng-seed = /bits/ 64 <0 0 0 0 0 0 0 0>', 'rng-seed = ['+bytes(range(64)).hex(' ')+']')
dtb=subprocess.check_output(['dtc','-I','dts','-O','dtb'],input=source.encode())
enable=dtb.index(b"kite.net=0")+9
seed=dtb.index(bytes(range(64)))
if len(dtb)>65536:raise ValueError("DTB too large")
(root/'build/linux.dtb').write_bytes(dtb)
(root/'build/guest.h').write_text(f'#define INITRAMFS {size}u\n#define IMAGE_SIZE {len(kernel)}u\n#define DTB_NET {enable}u\n#define DTB_SEED {seed}u\n')
