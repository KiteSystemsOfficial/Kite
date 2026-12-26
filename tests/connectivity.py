"""Headless, disposable checks. Only --online contacts the internet."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import *
def click_wifi(p):
    click(p,520,29)
    click(p,1076,79)
def open_test(p,log,passed):
    before=log.stat().st_size
    click(p,455,545)
    expected=b'HTTPS check '+(b'passed' if passed else b'unsuccessful')
    deadline=time.monotonic()+90
    while time.monotonic()<deadline and p.poll() is None:
        new=log.read_bytes()[before:]
        if b'HTTPS check ' in new or b'fault' in new:break
        time.sleep(.15)
    time.sleep(.35)
    snap(p,"connection-pass" if passed else "connection-blocked")
    assert expected in log.read_bytes()[before:],log.read_bytes()[before:][-220:]
def scenario(online):
    with tempfile.TemporaryDirectory() as folder:
        with machine(Path(folder),network=True,restricted=not online) as (p,log):
            click_wifi(p)
            snap(p,'connection-ready')
            open_test(p,log,online)
            assert b'guest memory cleared' in log.read_bytes()
            click(p,868,291)
            snap(p,'connection-paused')
            assert b'internet paused' in log.read_bytes()
            click(p,902,547)
            click(p,944,79)
            snap(p,'connection-security')
            click(p,843,351)
            assert b'internet allowed' in log.read_bytes()
            click(p,858,569)
            click(p,219,27)
            wait_for(log,b'Firefox reader attached',p,85)
            click_wifi(p)
            click(p,862,291)
            assert log.read_bytes().count(b'internet paused')==2
            click(p,862,291)
            assert log.read_bytes().count(b'internet allowed')==2
            open_test(p,log,online)
            assert log.read_bytes().count(b'guest memory cleared')==1
            print('PASS  Connection test, Security switch and active browser pause/resume')
def reopen():
    with tempfile.TemporaryDirectory() as folder:
        with machine(Path(folder),network=True,restricted=True) as (p,log):
            click_wifi(p)
            click(p,870,290);click(p,900,545)
            click(p,215,26)
            wait_for(log,b'Firefox reader attached',p,80)
            assert b'guest network absent' in log.read_bytes()
            click_wifi(p);click(p,870,290)
            snap(p,'wifi-reopen')
            click(p,707,545)
            assert b'internet allowed' not in log.read_bytes() and b'guest memory cleared' not in log.read_bytes()
            click(p,870,290);click(p,850,545)
            wait_for(log,b'filtered virtual network enabled',p,15)
            assert b'guest memory cleared' in log.read_bytes()
            print('PASS  Offline browser requires explicit confirmation before reopening')
def detached():
    with tempfile.TemporaryDirectory() as folder:
        with machine(Path(folder)) as (p,log):
            typekeys(p,"wi-fi\n")
            snap(p,'connection-offline')
            click(p,870,290)
            click(p,455,545)
            assert b'Firefox session requested' not in log.read_bytes()
            assert b'internet allowed' not in log.read_bytes()
            print('PASS  Offline launch cannot acquire an adapter')
if __name__=='__main__':
    os.umask(0o077)
    if sys.argv[1:]==['--online']:scenario(True)
    else:detached();scenario(False);reopen()
