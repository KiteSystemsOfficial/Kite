"""Exercise GPU composition and the real nested browser without a network."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import *

def compare(p,reference):
    frames=set()
    for page,code in [('Terminal',None),('Settings','f4'),('Files','f5')]:
        if code:
            qmp(p,'send-key',keys=[dict(type='qcode',data=code)])
            time.sleep(.6)
        dest=ROOT/'build'/('metal-'+page+'.ppm')
        qmp(p,'screendump',filename=str(dest))
        pixels=dest.read_bytes()
        assert pixels.startswith(b'P6\n2560 1600\n255\n')
        assert pixels==(reference/('ARM64-'+page+'.ppm')).read_bytes(),page
        frames.add(hash(pixels))
        print(page,'matches reference at all 4,096,000 pixels')
    assert len(frames)==3

def test(folder,reference):
    with accelerator(True,IMAGE.resolve()) as fd:
        assert fd is not None
        with machine(folder,gpu_fd=fd,cores=2,clock='2026-12-20T11:35:00') as (p,log):
            assert b'ready with GPU' in log.read_bytes()
            compare(p,reference)
            click(p,211,28)
            wait_for(log,b'Firefox reader attached',p,85)
            time.sleep(1.5)
            assert b'guest network absent' in log.read_bytes()
            snap(p,'metal-browser')
            click(p,1060,656)
            click(p,1242,705)
            wait_for(log,b'visible page excerpt received',p,20)
            wait_for(log,b'E4B generation started',p,10)
            click(p,1060,656)
            wait_for(log,b'E4B stopped',p,10)
            snap(p,'metal-stopped')
            click(p,1060,656)
            click(p,1242,705)
            wait_for(log,b'reply complete',p,110)
            events=log.read_bytes().split(b'E4B stopped')[-1]
            assert b'visible page excerpt received' in events and b'E4B token decoded' in events
            time.sleep(.6)
            snap(p,'metal-answer')
            print('Offline Firefox, Stop and second Gemma reply passed.')
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory() as tmp:
        test(Path(tmp),Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'build')
