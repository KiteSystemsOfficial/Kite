"""One accelerated ARM computer. Kite alone starts the nested browser guest."""
import sys,os,subprocess,shutil,tempfile,platform,argparse,fcntl,resource
from pathlib import Path
from contextlib import contextmanager
import select,socket
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'vm'))
from check import verify
M=1<<20
IMAGE=ROOT/'Kite-ARM64.img'
QEMU=shutil.which('qemu-system-aarch64') or '/opt/homebrew/bin/qemu-system-aarch64'
MAC_ARM=sys.platform=='darwin' and platform.machine()=='arm64'
def quoted(path):return str(path).replace(',',',,')
def main_args(folder,disk,accel='hvf',network=True,restricted=False,firmware=None,cores=None):
    if firmware is None:firmware=ROOT/'Kite-ARM64.bin'
    cmd=[QEMU,'-machine','virt,virtualization=on,gic-version=3,its=off,acpi=on',
        '-accel',accel,'-cpu','host' if accel!='tcg' else 'cortex-a76','-smp',str(cores or min(2,os.cpu_count() or 1)) if accel!='tcg' else '1',
        '-m','1920M,slots=4,maxmem=12G','-nodefaults','-no-user-config','-no-reboot',
        '-bios',str(firmware),'-name','Kite OS — ARM64','-rtc','base=localtime',
        '-global','virtio-mmio.force-legacy=false','-device','ramfb','-device','virtio-keyboard-device',
        '-device','virtio-tablet-device','-device','virtio-rng-device',
        '-drive',f'if=none,format=raw,id=kfs,file={quoted(disk)}','-device','virtio-blk-device,drive=kfs']
    if network:
        cmd+=['-netdev','user,id=uplink,ipv6=off'+(',restrict=on' if restricted else ''),
              '-device','virtio-net-device,netdev=uplink,mac=52:54:00:12:34:56']
    else:cmd+=['-nic','none']
    # The file descriptor is opened read-only. Any writes are private to
    # QEMU. The kernel maps both regions read-only and execute-never.
    for name,off,mb,base in [('weights',4,4992,0x100000000),('guest',4996,256,0x280000000)]:
        cmd+=['-object',f'memory-backend-file,id={name},mem-path={quoted(IMAGE)},offset={off*M},size={mb}M,share=off,readonly=on,rom=off',
              '-device',f'pc-dimm,addr={hex(base)},memdev={name}']
    return cmd
def stop(p):
    if p and p.poll() is None:
        p.terminate()
        try:p.wait(timeout=5)
        except subprocess.TimeoutExpired:p.kill();p.wait()
@contextmanager
def accelerator(enabled,image=IMAGE):
    """Grant one temporary buffer to this VM and its optional local GPU.
    No USB, physical disks, credentials, or VM monitor are passed to it.
    """
    backend=ROOT/'vm/KiteGPU'
    if not enabled or not MAC_ARM:
        yield None
        return
    with tempfile.TemporaryFile() as private:
        private.truncate(44*M)
        fd=private.fileno()
        task=None
        try:
            try:
                task=subprocess.Popen([backend,str(fd),image],pass_fds=(fd,),stdin=subprocess.PIPE,
                                      stdout=subprocess.PIPE)
                if not select.select([task.stdout],[],[],15)[0] or task.stdout.readline()!=b'READY\n':
                    reason=task.poll()
                    raise RuntimeError('The optional GPU did not initialise (%s).'%('timeout' if reason is None else 'exit '+str(reason)))
            except (OSError,RuntimeError) as e:
                print(str(e),'Using the built-in ARM64 CPU engine.',flush=True)
                stop(task)
                task=None
            yield fd if task else None
        finally:
            if task:
                task.stdin.close()
                try:task.wait(timeout=3)
                except subprocess.TimeoutExpired:stop(task)
                task.stdout.close()
            # No VM process owns the mapping after exit.
            private.truncate(0)
def attach(cmd,fd):
    if fd is None:return ()
    cmd+=['-object',f'memory-backend-file,id=kg,mem-path=/dev/fd/{fd},size=44M,share=on',
          '-device','pc-dimm,addr=0x2c0000000,memdev=kg',
          '-fw_cfg','name=opt/kite/accelerator-v2,string=1']
    return (fd,)
@contextmanager
def _radio_pair():
    # Private, unnamed sockets. The launcher relays no data. Only the VM
    # and the adapter inherit an endpoint. No listening port or key file.
    host,guest=socket.socketpair()
    with host,guest:
        yield host,guest

@contextmanager
def wireless(enabled):
    """Optional Wi-Fi controls, separate from the network, GPU and personal volume."""
    if not enabled or not MAC_ARM:
        yield None
        return
    with tempfile.TemporaryFile() as port, _radio_pair() as (host,guest):
        port.truncate(2*M)
        fd=port.fileno()
        task=None
        try:
            try:
                app=ROOT/'vm/KiteWiFi.app'
                subprocess.run(['/usr/bin/codesign','--verify','--strict',app],check=True,timeout=8)
                task=subprocess.Popen([app/'Contents/MacOS/KiteWiFi',str(fd),str(host.fileno())],
                    pass_fds=(fd,host.fileno()),stdin=subprocess.PIPE,stdout=subprocess.PIPE)
                host.close()
                if not select.select([task.stdout],[],[],8)[0] or task.stdout.readline()!=b'READY\n':
                    raise RuntimeError('Wi-Fi controls did not start.')
            except (OSError,RuntimeError,subprocess.SubprocessError):
                print('Wi-Fi controls unavailable. Using the shared network.',flush=True)
                stop(task)
                task=None
            yield (fd,guest.fileno()) if task else None
        finally:
            if task:
                task.stdin.close()
                try:task.wait(timeout=3)
                except subprocess.TimeoutExpired:stop(task)
                task.stdout.close()
            port.truncate(0)
def wireless_device(cmd,device):
    if device is None:return ()
    if '-netdev' not in cmd:raise ValueError('Wi-Fi controls require networking')
    fd,tx=device
    if '-serial' not in cmd:cmd+=['-serial','null']
    if cmd.count('-serial')!=1 or cmd[cmd.index('-serial')+1]=='none':
        raise ValueError('The Wi-Fi adapter needs the second serial port')
    cmd+=['-object',f'memory-backend-file,id=kw,mem-path=/dev/fd/{fd},size=2M,share=on',
          '-device','pc-dimm,addr=0x2d0000000,memdev=kw',
          '-chardev',f'socket,id=kwtx,fd={tx}','-serial','chardev:kwtx',
          '-fw_cfg','name=opt/kite/wireless-v2,string=1']
    return (fd,tx)
def launch():
    parser=argparse.ArgumentParser()
    group=parser.add_mutually_exclusive_group()
    for name in ['--fullscreen','--windowed','--check','--verify-only']:
        group.add_argument(name,action='store_true')
    parser.add_argument('--offline',action='store_true')
    parser.add_argument('--shared-network-only',action='store_true',help='share the host connection without the Wi-Fi picker')
    accel=parser.add_mutually_exclusive_group()
    accel.add_argument('--tcg',action='store_true',help='portable ARM64 software emulation')
    accel.add_argument('--kvm',action='store_true',help='Linux ARM64 hosts exposing virtual EL2')
    parser.add_argument('--cpu-only',action='store_true',help='leave the virtual GPU disconnected')
    parser.add_argument('--cores',type=int,choices=range(1,7),help='hardware VM CPUs including the desktop')
    a=parser.parse_args()
    os.umask(0o077)
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    print('Verifying the Kite ARM64 preview, Gemma and Firefox…',flush=True)
    boot,has_gpu,has_wifi=verify(devices=True)
    if not 4096<boot<4*M or IMAGE.stat().st_size!=5252*M:raise ValueError('Incorrect firmware or image length')
    if a.verify_only:
        print('Preview verified. No personal data was opened.')
        return 0
    import newdisk
    if not shutil.which(QEMU):raise RuntimeError('Install QEMU with qemu-system-aarch64 first.')
    if a.kvm and (not sys.platform.startswith('linux') or platform.machine() not in ('aarch64','arm64')):
        raise RuntimeError('KVM requires an ARM64 Linux host here.')
    mode='kvm' if a.kvm else 'hvf' if MAC_ARM and not a.tcg else 'tcg'
    if a.cores and (a.cores>(os.cpu_count() or 1) or (mode=='tcg' and a.cores!=1)):
        raise ValueError('Choose a core count supported by this host and accelerator.')
    if mode=='tcg':print('Running in CPU emulation mode.',flush=True)
    with tempfile.TemporaryDirectory(prefix='kite-arm-') as tmp:
        tmp=Path(tmp)
        firmware=tmp/'Kite.bin'
        with IMAGE.open('rb') as stream:firmware.write_bytes(stream.read(boot))
        folder=tmp if a.check else ROOT/'vm/Session'
        if folder.is_symlink():raise ValueError('Expected a local ARM session folder')
        folder.mkdir(mode=0o700,exist_ok=True)
        lock=(folder/'.lock').open('a+b')
        try:fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:raise RuntimeError('Kite ARM64 is already running.')
        disk=folder/'Personal.img'
        newdisk.prepare(disk)
        use_wireless=has_wifi and not (a.offline or a.check or a.shared_network_only)
        with accelerator(mode=='hvf' and has_gpu and not a.cpu_only) as fd, wireless(use_wireless) as radio_fd:
            # On the test machine a separate display and inference CPU
            # suffice with the GPU. Fan out more rows in CPU-only mode.
            cores=a.cores or min(2 if fd is not None else 6,os.cpu_count() or 1)
            cmd=main_args(tmp,disk,mode,not (a.offline or a.check),firmware=firmware,cores=cores)
            cmd+=['-monitor','none']
            handles=attach(cmd,fd)+wireless_device(cmd,radio_fd)
            return execute(cmd,a,tmp,mode,handles)
def execute(cmd,a,tmp,mode,handles):
    if a.check:
        import time
        log=tmp/'serial'
        cmd+=['-display','none','-serial','file:'+str(log)]
        p=subprocess.Popen(cmd,stdin=subprocess.DEVNULL,pass_fds=handles)
        try:
            limit=time.monotonic()+(160 if mode=='tcg' else 35)
            while p.poll() is None and time.monotonic()<limit:
                time.sleep(.15)
                info=log.read_bytes() if log.exists() else b''
                if b'Terminal ready' in info:
                    if b'Gemma 4 E4B ready' not in info:raise RuntimeError('Gemma did not initialise')
                    print(info.decode(errors='replace'),end='')
                    return 0
            raise RuntimeError('Boot did not reach Terminal. Check EL2 support or use --tcg.')
        finally:stop(p)
    display='cocoa' if sys.platform=='darwin' else 'gtk'
    display+=',full-screen='+('off' if a.windowed else 'on')+',zoom-to-fit=on,show-cursor=off'
    if sys.platform=='darwin':display+=',zoom-interpolation=on'
    cmd+=['-display',display]
    if '-serial' not in cmd:cmd+=['-serial','none']
    if MAC_ARM:print('Starting Kite. Control + Option + G releases the pointer. Command + F toggles full screen.',flush=True)
    else:print('Starting Kite ARM64.',flush=True)
    p=subprocess.Popen(cmd,stdin=subprocess.DEVNULL,pass_fds=handles)
    try:return p.wait()
    finally:stop(p)
if __name__=='__main__':
    try:sys.exit(launch())
    except KeyboardInterrupt:sys.exit(130)
    except (OSError,ValueError,RuntimeError,subprocess.CalledProcessError) as exc:sys.exit(str(exc))
