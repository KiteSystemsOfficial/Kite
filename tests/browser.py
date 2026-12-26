"""Test nested Firefox, including tab switching and retained page state."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nested import *
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory(dir='/private/tmp') as f:test(Path(f))
