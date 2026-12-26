"""Offline launcher test with synthetic chats. No original personal disk."""
import sys,os,time,tempfile,resource
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import *
def reply(p,log,question='name the capital of france in one word',label='initial',checkInput=False):
    typekeys(p,question)
    time.sleep(.2)
    mark=log.stat().st_size
    t=time.monotonic()
    typekeys(p,'\n')
    for target,timeout in ((b'generation started',4),(b'token decoded',140),(b'reply complete',180)):
        while target not in log.read_bytes()[mark:]:
            assert p.poll() is None and time.monotonic()-t<timeout
            assert not any(bad in log.read_bytes()[mark:] for bad in [b'generation failed',b'deadline',b'fault'])
            time.sleep(.01)
        print(label,target,'%.3fs'%(time.monotonic()-t))
        if checkInput and target==b'generation started':
            time.sleep(.18)
            def frame():
                qmp(p,'screendump',filename=str(log.parent/'input.ppm'))
                return (log.parent/'input.ppm').read_bytes()[17+2560*3*1322:17+2560*3*1422]
            orig=frame()
            t0=time.monotonic();typekeys(p,'x')
            while frame()==orig:assert time.monotonic()-t0<3
            print("input while busy, including screenshot %.3fs"%(time.monotonic()-t0))
            qmp(p,'send-key',keys=[dict(type='qcode',data='backspace')],**{'hold-time':12})
    time.sleep(.25)
    snap(p,label)
    assert b'Firefox session requested' not in log.read_bytes()
    print('counted decoded tokens',log.read_bytes()[mark:].count(b'token decoded'))

def bench(cores,gpu):
    suffix=('gpu' if gpu else 'cpu')+str(cores)
    used=os.times()
    with tempfile.TemporaryDirectory() as tmp, accelerator(gpu,IMAGE.resolve()) as fd:
        assert not gpu or fd is not None
        with machine(Path(tmp),gpu_fd=fd,cores=cores) as (p,log):
            assert (b'ready with GPU' in log.read_bytes())==gpu
            assert ('active CPUs '+str(cores)).encode() in log.read_bytes()
            reply(p,log,label=suffix+'-first',checkInput=True)
            for prompt,ename in [('name the capital of france in one word','-repeat'),
                ('name the capital of spain in one word','-changed'),
                ('write only the numbers one two three four five in words','-five')]:
                click(p,1098,88)
                reply(p,log,prompt,suffix+ename)
    final=os.times()
    print('total child CPU seconds %.2f'%(final.children_user+final.children_system-used.children_user-used.children_system))
if __name__=='__main__':
    os.umask(0o077)
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    for test in sys.argv[1:] or ['cpu4']:
        if test not in {kind+str(i) for i in range(1,7) for kind in ('cpu','gpu')}:
            raise SystemExit('Use cpu1 through cpu6 or gpu1 through gpu6')
        bench(int(test[-1]),test.startswith('gpu'))
