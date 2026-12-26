"""Disposable VM. --online uses only the route monitor and public HTTPS.
A private test socket and invented rows exercise sign-in without any radio.
--discover is an explicit hardware scan only if access has already been granted.
It does not record names, capture the screen, select a row or attempt to join."""
import mmap,struct,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import *
from connectivity import click_wifi,open_test
def host(folder):
    with accelerator(True) as gpu,wireless(True) as radio:
        assert radio is not None
        with machine(folder,network=True,radio_fd=radio,gpu_fd=gpu) as (p,log):
            assert b'wireless control page ready' in log.read_bytes()
            click_wifi(p)
            time.sleep(.5)
            snap(p,'wifi-current')
            open_test(p,log,True)
            snap(p,'wifi-tested')
            click(p,896,544)
            click(p,205,27)
            wait_for(log,b'Firefox reader attached',p,85)
            click(p,397,92)
            typekeys(p,'example.org\n')
            time.sleep(.5);click(p,865,562);time.sleep(12)
            snap(p,'wifi-browser')
            assert b'filtered virtual network enabled' in log.read_bytes()
            assert b'fault' not in log.read_bytes()
            print('PASS  Live adapter startup, internet test and browser launch')
def discover(folder):
    app=ROOT/'vm/KiteWiFi.app/Contents/MacOS/KiteWiFi'
    verify(devices=True)
    status=subprocess.check_output([app,'--access-status'],timeout=8)
    if status.strip()!=b'Network name access allowed.':
        print('SKIP  Please grant access first. No scan requested.')
        return
    with wireless(True) as radio:
        assert radio is not None
        with mmap.mmap(radio[0],48,access=mmap.ACCESS_READ) as control:
            def field(offset):return struct.unpack_from('<I',control,offset)[0]
            with machine(folder,network=True,restricted=True,radio_fd=radio) as (p,log):
                click_wifi(p)
                click(p,615,546)
                assert field(20)==1
                deadline=time.monotonic()+30
                while field(16)!=field(32) and time.monotonic()<deadline:time.sleep(.15)
                state=field(36)
                found=0<field(44)<=48 and state==3
                click(p,875,544)
                time.sleep(.4)
                assert field(20)==4 and field(44)==0
                if found:print('PASS  Built-in radio returned nearby entries. Closed without joining or recording names.')
                else:print('No visible entries. Adapter status',state)
def fixture(folder):
    import threading,select
    with tempfile.TemporaryFile() as page:
        page.truncate(2*M)
        raw=mmap.mmap(page.fileno(),4096)
        def write(offset,*values):struct.pack_into('<'+'I'*len(values),raw,offset,*values)
        def read(offset):return struct.unpack_from('<I',raw,offset)[0]
        write(0,0x3246574b,1,2,1)
        ending=threading.Event()
        def heartbeat():
            while not ending.wait(.5):write(4,read(4)+1)
        worker=threading.Thread(target=heartbeat,daemon=True);worker.start()
        def result(state):
            write(36,state);write(32,read(16))
            time.sleep(.34)
        def rows(version):
            assert read(20)==1
            write(40,version,5)
            for i,(name,kind) in enumerate([(b'Example home',2),(b'Studio',3),(b'Guest',4),(b'Office',5),(b'Other\x07',1)]):
                struct.pack_into('<BBBB32s',raw,48+36*i,len(name),kind,4-i%4,int(i==0),name)
            result(3)
        key='frost-moon-8'
        def silent():
            assert not select.select([radio],[],[],.15)[0],'Unexpected reply'
        def confirm(index,text,version):
            assert (read(20),read(24),read(28))==(2,version,index)
            silent()
            write(1776,read(16)-1);write(36,12);time.sleep(.2);silent()
            write(1776,read(16))
            data=b''
            while len(data)<80:
                packet=radio.recv(80-len(data))
                assert packet,'Unexpected disconnect'
                data+=packet
            assert struct.unpack('<4IB63s',data)==(0x3246574b,read(16),version,index,len(text),text.encode().ljust(63,b'\0'))
            assert key.encode() not in raw[:]
            silent()
        radio,port=socket.socketpair()
        radio.settimeout(4)
        with radio,port,machine(folder,network=True,restricted=True,radio_fd=(page.fileno(),port.fileno())) as (p,log):
            click_wifi(p)
            assert read(16)==0
            click(p,844,351)
            assert read(16)==0  # retired settings button
            click(p,615,546)
            rows(44);snap(p,'wifi-sample')
            seq=read(16)
            click(p,467,320);click(p,467,454)
            assert read(16)==seq
            click(p,467,365)
            typekeys(p,'short\n')
            assert read(16)==seq
            click(p,704,545);silent()
            click(p,467,365);typekeys(p,key)
            snap(p,'wifi-join')
            click(p,860,545);write(36,11);silent()
            click(p,697,543);assert read(20)==4
            write(1776,seq+1);write(36,12);silent()
            click(p,615,546);rows(45)
            click(p,487,545);snap(p,'wifi-more')
            click(p,470,320);snap(p,'wifi-open')
            assert read(20)==1
            click(p,850,543);confirm(4,'',45)
            result(7);snap(p,'wifi-cancel')
            click(p,401,545);click(p,465,361)
            typekeys(p,key+'\n');time.sleep(.2)
            confirm(1,key,45)
            result(16);snap(p,'wifi-retry')
            seq=read(16);click(p,852,545);assert read(16)==seq
            typekeys(p,key);click(p,850,545);confirm(1,key,45)
            result(9);snap(p,'wifi-sim-joined')
            click(p,615,546);rows(46)
            click(p,465,361);typekeys(p,key);write(40,0);time.sleep(.4)
            typekeys(p,'\n');silent();assert read(20)==4
            click(p,705,542)
            write(40,47,49);result(3)
            seq=read(16);click(p,488,320)
            assert read(16)==seq
            click(p,705,542);result(4);snap(p,'wifi-permission')
            click(p,705,542);result(5);snap(p,'wifi-power')
            click(p,705,542);assert read(20)==3
            result(14);rows(48)
            click(p,465,361);typekeys(p,key);click(p,915,236)
            assert read(20)==4;silent()
            click(p,1076,79)
            write(8,1,2);time.sleep(.4);snap(p,'wifi-lost')
            click(p,882,545)
            samples=(b'Example home',b'Studio',b'Guest',b'Office',key.encode())
            assert not any(k in log.read_bytes() for k in samples)
        ending.set();worker.join()
        raw.close()
        disk=(folder/'personal.img').read_bytes()
        assert not any(k in disk for k in (b'Example home',key.encode()))
        print('PASS  Simulated Wi-Fi rows, masked entry, cancel, approved open and protected joins, retry, stale list, malformed input, permissions, power and no key in mailbox, log or profile')
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory() as d:
        if sys.argv[1:]==['--online']:host(Path(d))
        elif sys.argv[1:]==['--discover']:discover(Path(d))
        elif not sys.argv[1:]:fixture(Path(d))
        else:raise SystemExit('Use --online, --discover or no arguments.')
