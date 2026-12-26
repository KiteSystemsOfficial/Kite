"""Offline backup of the two sealed KFS banks only, without a decryption key.
Restore always creates a new file. The KFS process verifies both the passphrase
and authenticated content on the next boot. Never open an active VM disk."""
from pathlib import Path
import argparse, fcntl, hashlib, os, stat, struct
from newdisk import MARKER, MIB

MAGIC=b"KITE-SEALED-V1\0\0"
def require(ok,why):
    if not ok:raise ValueError(why)
def read_exact(f,n):
    data=f.read(n)
    require(len(data)==n,'Incomplete backup or volume')
    return data
def size(h,side):
    magic,gen,n,_,inv,slot=struct.unpack_from('<6I',h)
    require(magic==0x3453464b and inv==~gen&0xffffffff and side==slot and
            1<=n<=4095120,'Both recovery copies must be encrypted and complete')
    return (n+511)//512*512
def snapshot(f):
    length=os.fstat(f.fileno()).st_size
    require(length%512==0 and 8*MIB<=length<=0xfffffff*512,'Unexpected drive size')
    require(read_exact(f,16)==MARKER,'This is not a Kite personal disk')
    contents=[MAGIC,struct.pack('<Q',length)]
    for i in range(2):
        f.seek((1+i*4096)*512)
        h=read_exact(f,512)
        n=size(h,i);base=min(n,4095*512)
        contents.extend((h,read_exact(f,base)))
        if n>base:
            f.seek((8193+i*4095)*512);contents.append(read_exact(f,n-base))
    data=b''.join(contents)
    return data+hashlib.sha256(data).digest()
def restore(data,dst):
    require(data[:16]==MAGIC and hashlib.sha256(data[:-32]).digest()==data[-32:],'Backup integrity check failed')
    length,=struct.unpack_from('<Q',data,16)
    require(length%512==0 and 8*MIB<=length<=0xfffffff*512,'Invalid backup length')
    cursor=24
    dst.write(MARKER);dst.truncate(length)
    for i in range(2):
        h=data[cursor:cursor+512]
        n=size(h,i);base=min(n,4095*512)
        cursor+=512
        dst.seek((1+i*4096)*512);dst.write(h);dst.write(data[cursor:cursor+base])
        if n>base:
            dst.seek((8193+i*4095)*512);dst.write(data[cursor+base:cursor+n])
        cursor+=n
    require(cursor==len(data)-32,'Unexpected data after snapshots')
def transfer(mode,source,destination):
    fd=os.open(source,os.O_RDONLY|os.O_NOFOLLOW)
    with os.fdopen(fd,'rb') as src:
        require(stat.S_ISREG(os.fstat(fd).st_mode),'Choose a regular file')
        fcntl.lockf(src,fcntl.LOCK_SH|fcntl.LOCK_NB)
        if mode=='save':
            data=snapshot(src);src.seek(0)
            require(snapshot(src)==data,'Profile changed. Shut down the VM and retry.')
        else:
            require(0<os.fstat(fd).st_size<=9*MIB,'Invalid backup size')
            data=src.read()
        with os.fdopen(os.open(destination,os.O_CREAT|os.O_EXCL|os.O_RDWR,0o600),'w+b') as target:
            try:
                if mode=='save':target.write(data)
                else:restore(data,target)
                target.flush();os.fsync(target.fileno());target.seek(0)
                require((target.read() if mode=='save' else snapshot(target))==data,'Verification failed')
            except BaseException:
                if os.path.samestat(os.fstat(target.fileno()),os.lstat(destination)):os.unlink(destination)
                raise
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('mode',choices=('save','restore'))
    p.add_argument('source',type=Path)
    p.add_argument('destination',type=Path)
    try:
        a=p.parse_args();transfer(a.mode,a.source,a.destination)
    except (ValueError,OSError,struct.error) as exc:raise SystemExit(str(exc))
    print('Verified the new file. Keep the original until you have tested the restored copy in Kite.')
