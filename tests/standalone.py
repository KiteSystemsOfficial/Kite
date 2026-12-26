"""Verify that only the shipping files are needed and altered launch tools fail closed."""
from pathlib import Path
import shutil,tempfile,subprocess,os
root=Path(__file__).resolve().parent.parent
with tempfile.TemporaryDirectory(dir=root/'build') as temp:
    folder=Path(temp)
    files=['run.py','Run Kite ARM64.command','Back up Kite.command','vm/development-public.pem',
           'vm/release.sig','vm/release.json','vm/check.py','vm/newdisk.py','vm/backup.py']
    (folder/'vm').mkdir()
    for name in files:shutil.copy2(root/name,folder/name)
    # The detached test uses an APFS clone of the read-only release.
    subprocess.run(['/bin/cp','-c',root/'Kite-ARM64.img',folder/'Kite-ARM64.img'],check=True)
    run=folder/'Run Kite ARM64.command'
    subprocess.run([run,'--check'],cwd=folder,check=True)
    assert not (folder/'vm/Session').exists()
    print('Standalone ARM64 kit booted without external source or build files.',flush=True)
    with (folder/'vm/backup.py').open('ab') as f:f.write(b'\n# changed test copy\n')
    r=subprocess.run([run,'--verify-only'],capture_output=True,cwd=folder)
    assert r.returncode and b'Integrity check failed for vm/backup.py' in r.stderr,(r.returncode,r.stdout,r.stderr)
    print('Altered preview tool was rejected before startup.')
    radio=root/'vm/KiteWiFi.app'
    if radio.is_dir():
        shutil.copy2(root/'vm/backup.py',folder/'vm/backup.py')
        shutil.copytree(radio,folder/'vm/KiteWiFi.app')
        with (folder/'vm/KiteWiFi.app/Contents/Info.plist').open('ab') as f:f.write(b' ')
        r=subprocess.run([run,'--verify-only'],capture_output=True,cwd=folder)
        assert r.returncode and b'Integrity check failed for vm/KiteWiFi.app' in r.stderr,r.stderr
        print('Altered Wi-Fi bundle was rejected before startup.')
