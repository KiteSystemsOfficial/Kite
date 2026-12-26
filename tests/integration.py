"""Offline feedback from the nested Firefox view into the local model."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import *
def integrated(folder):
    with machine(folder) as (p,log):
        click(p,211,28)
        wait_for(log,b'Firefox reader attached',p,70)
        time.sleep(2)
        assert b'guest network absent' in log.read_bytes()
        click(p,1060,656)
        click(p,1242,705)
        time.sleep(2)
        snap(p,'sidebar-request')
        try:
            wait_for(log,b'visible page excerpt received',p,18)
            wait_for(log,b'E4B generation started',p,10)
            click(p,1060,656)
            wait_for(log,b'E4B stopped',p,12)
            snap(p,'sidebar-stopped')
        finally:
            (ROOT/'build/integration.log').write_bytes(log.read_bytes())
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory(dir='/private/tmp') as f:integrated(Path(f))
