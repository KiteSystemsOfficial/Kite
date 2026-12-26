import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import *
def test(folder):
    with machine(folder,network=True,restricted=True) as (p,log):
        assert b"EL2 guest facility available" in log.read_bytes()
        click(p,212,29)
        wait_for(log,b'Firefox session requested',p,10)
        try:
            wait_for(log,b'first Firefox frame',p,100)
            wait_for(log,b'Firefox reader attached',p,18)
            time.sleep(2)
            snap(p,'nested')
            click(p,665,29)
            snap(p,'files-live')
            click(p,214,29)
            snap(p,'return')
        finally:
            (ROOT/'build/nested.log').write_bytes(log.read_bytes())
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory(dir='/private/tmp') as f:test(Path(f))
