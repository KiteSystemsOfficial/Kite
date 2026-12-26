import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from boot import *
from contextlib import contextmanager

def click(p,x,y):
    a,b=x*32768//1280,y*32768//800
    def button(down):return dict(type="btn",data=dict(button="left",down=down))
    qmp(p,'input-send-event',events=[dict(type='abs',data=dict(axis=axis,value=coord)) for axis,coord in [('x',a),('y',b)]]+[button(True)])
    time.sleep(.07);qmp(p,'input-send-event',events=[button(False)]);time.sleep(.24)
def typekeys(p,text):
    for ch in text:
        name={' ':'spc','\n':'ret','.':'dot','-':'minus',',':'comma'}.get(ch,ch)
        qmp(p,'send-key',keys=[{'type':'qcode','data':name}],**{'hold-time':12})
        time.sleep(.027)
def snap(p,name):
    path=ROOT/'build'/name
    qmp(p,'screendump',filename=str(path.with_suffix('.ppm')))
    subprocess.run(['sips','-s','format','png','-Z','1152',str(path.with_suffix('.ppm')),'--out',str(path.with_suffix('.png'))],check=True,stdout=subprocess.DEVNULL)

@contextmanager
def machine(folder,expected=b'Terminal ready',network=False,restricted=False,gpu_fd=None,cores=None,clock=None,radio_fd=None):
    disk=folder/'personal.img';newdisk.prepare(disk)
    log=folder/'console'
    log.write_bytes(b'')
    cmd=main_args(folder,disk,'hvf',network,restricted,cores=cores)+['-display','none','-qmp','stdio','-serial','file:'+str(log)]
    if clock:cmd[cmd.index('-rtc')+1]='base='+clock
    handles=attach(cmd,gpu_fd)+wireless_device(cmd,radio_fd)
    p=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,bufsize=0,pass_fds=handles)
    try:
        wait_for(log,expected,p)
        p.stdout.readline();qmp(p,'qmp_capabilities')
        yield p,log
        qmp(p,'quit');p.wait(timeout=4)
    finally:
        stop(p)
        if log.exists():print(log.read_text(errors='replace')[-1120:],flush=True)

def session(folder):
    with machine(folder) as (p,log):
        typekeys(p,"name the capital of france in one word\n")
        wait_for(log,b'generation started',p,8)
        snap(p,'thinking')
        wait_for(log,b'reply complete',p,190)
        time.sleep(.4)
        snap(p,'answer')
    with machine(folder) as (p,log):
        assert b'restored personal volume' in log.read_bytes()
        snap(p,'restored')
        click(p,520,29);snap(p,'settings')
        click(p,664,29);snap(p,'files')
        click(p,210,29);wait_for(log,b'Firefox session requested',p,6)
        print("Guest request and saved profile OK")
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory(dir='/private/tmp') as f:session(Path(f))
