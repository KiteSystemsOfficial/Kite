import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import *
def network(folder):
    with machine(folder,network=True) as (p,log):
        click(p,211,28)
        wait_for(log,b'Firefox reader attached',p,70)
        assert b"filtered virtual network enabled" in log.read_bytes()
        time.sleep(1.5)
        click(p,393,92)
        typekeys(p,"example.org\n")
        time.sleep(.5)
        snap(p,'review')
        click(p,865,562)
        time.sleep(13)
        snap(p,'site')
        (ROOT/'build/browsing.log').write_bytes(log.read_bytes())
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory(dir='/private/tmp') as f:network(Path(f))
