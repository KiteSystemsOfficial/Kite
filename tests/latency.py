"""Repeatable offline VM latency test. Generated text is inspected in the saved screenshots."""
import sys,time,os,tempfile,resource,statistics
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import *

def measure(p,log,question,name):
    typekeys(p,question)
    time.sleep(.20)
    offset=log.stat().st_size
    t=time.monotonic()
    typekeys(p,'\n')
    times=[]
    while True:
        data=log.read_bytes()[offset:]
        dt=time.monotonic()-t
        while len(times)<data.count(b'token decoded'):times.append(dt)
        if b'reply complete' in data:break
        if (not times and dt>42) or b'Firefox session requested' in data or p.poll() is not None or dt>125 or any(e in data for e in (b'fault',b'deadline',b'generation failed')):
            if p.poll() is None:snap(p,name+'-timeout')
            raise RuntimeError((name,data[-500:]))
        time.sleep(.004)
    assert times and b'Firefox session requested' not in data
    rate=('%.2f tokens/s across streamed tokens'%((len(times)-1)/(times[-1]-times[0]))) if times[-1]>times[0] else ''
    print(name,'first %.3fs  finished %.3fs  %d tokens'%(times[0],dt,len(times)),rate,flush=True)
    time.sleep(.25)
    snap(p,name)

def test(name,gpu=True,cores=2):
    with tempfile.TemporaryDirectory() as tmp:
        used=os.times()
        t=time.monotonic()
        with accelerator(gpu,IMAGE.resolve()) as fd:
            assert not gpu or fd is not None
            with machine(Path(tmp),cores=cores,gpu_fd=fd) as (p,log):
                assert (b'ready with GPU' in log.read_bytes())==gpu
                print('Device and boot without image verification %.3fs'%(time.monotonic()-t),flush=True)
                measure(p,log,'name the capital of france in one word',name+'-first')
                click(p,1098,88)
                measure(p,log,'write only the numbers one two three four five in words',name+'-five')
                click(p,1098,88)
                measure(p,log,'in two sentences explain why the sky is blue offline only',name+'-sky')
                measure(p,log,'why is it red at sunset in one sentence offline only',name+'-follow')
        end=os.times()
        print('Child CPU %.2fs'%(end.children_system+end.children_user-used.children_system-used.children_user))
if __name__=='__main__':
    os.umask(0o077)
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    test(sys.argv[1],len(sys.argv)==2,int(sys.argv[2]) if len(sys.argv)>2 else 2)
