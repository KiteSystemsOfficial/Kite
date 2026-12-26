"""Briefly verify the actual Mac full-screen backend on a disposable offline disk."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import *
def run(folder):
    disk=folder/'test.img';newdisk.prepare(disk)
    log=folder/'console'
    cmd=main_args(folder,disk,network=False)
    cmd+=['-display','cocoa,full-screen=on,zoom-to-fit=on,show-cursor=off,zoom-interpolation=on','-serial','file:'+str(log),'-qmp','stdio']
    p=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,bufsize=0)
    try:
        wait_for(log,b'Terminal ready',p,26)
        p.stdout.readline();qmp(p,'qmp_capabilities')
        time.sleep(1.2)
        snap(p,'cocoa')
        qmp(p,'quit')
        print('QEMU Cocoa accepted full-screen mode, booted and produced a frame.')
    finally:
        stop(p)
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory(dir='/private/tmp') as f:run(Path(f))
