"""Offline desktop streaming, mid-reply Stop and fresh chat after Stop."""
from pathlib import Path
import os,sys,time,tempfile
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import *

def run(folder):
    with accelerator(True,IMAGE.resolve()) as fd:
        assert fd is not None
        with machine(folder,gpu_fd=fd,cores=2) as (p,log):
            typekeys(p,'in two sentences explain why the sky is blue offline only\n')
            wait_for(log,b'token decoded',p,30)
            time.sleep(.12)
            snap(p,'streaming')
            assert b'reply complete' not in log.read_bytes()
            click(p,1190,685)
            wait_for(log,b'E4B stopped',p,8)
            snap(p,'interrupted')
            click(p,1098,88)
            typekeys(p,'name the capital of spain in one word\n')
            wait_for(log,b'reply complete',p,30)
            end=log.read_bytes().split(b'E4B stopped')[-1]
            assert end.count(b'generation started')==end.count(b'reply complete')==1
            assert b'fault' not in end and b'Firefox session requested' not in end
            time.sleep(.25)
            snap(p,'after-stop')
            print('Streamed, cancelled and completed a different offline question.')
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory() as tmp:run(Path(tmp))
