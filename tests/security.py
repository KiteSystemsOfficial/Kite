import sys,secrets,string
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import *
def settings(p):
    click(p,520,28)
    click(p,941,79)
def scenario(folder):
    password=''.join(secrets.choice(string.ascii_lowercase) for _ in range(24))+'\n'
    with machine(folder,network=True,restricted=True) as (p,log):
        settings(p)
        click(p,417,350)
        typekeys(p,password);typekeys(p,password)
        wait_for(log,b'passphrase enabled',p,25)
        assert b'both banks encrypted' in log.read_bytes()
    import backup
    # Only the temporary fixture is enrolled. Test unlocking a restored copy.
    original=folder/'personal.img'
    original.rename(folder/'source.img')
    backup.transfer('save',folder/'source.img',folder/'backup.ksb')
    backup.transfer('restore',folder/'backup.ksb',original)
    print('Restored a separate two-bank backup')
    with machine(folder,b'sign-in required',network=True,restricted=True) as (p,log):
        typekeys(p,'incorrect test input\n')
        wait_for(log,b'unlock declined',p)
        time.sleep(2.5)
        typekeys(p,password)
        wait_for(log,b'Terminal ready',p,25)
        assert b'authenticated profile restored' in log.read_bytes()
        settings(p)
        click(p,839,349);click(p,865,565)
        click(p,211,29)
        wait_for(log,b'Firefox session requested',p,8)
        wait_for(log,b'Firefox reader attached',p,75)
        assert b'guest network absent' in log.read_bytes() and b'filtered virtual network enabled' not in log.read_bytes()
        snap(p,'offline')
        settings(p)
        click(p,411,351)
        wait_for(log,b'session locked',p,14)
        assert b'guest memory cleared' in log.read_bytes()
        assert b'context cache cleared' in log.read_bytes()
        assert password.strip().encode() not in log.read_bytes()
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory(dir='/private/tmp') as f:scenario(Path(f))
