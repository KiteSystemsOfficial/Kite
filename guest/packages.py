"""Assemble a fixed arm64 Firefox runtime without running package install scripts."""
import sys, json, re, hashlib, lzma, subprocess, concurrent.futures
from pathlib import Path
root=Path(sys.argv[1]).resolve()
lock=Path(__file__).with_name('packages.json')
cache=root/'debs'
cache.mkdir(parents=True,exist_ok=True)
if '--index' in sys.argv:
    index={}
    for kind,hashed in [('main','5b9a010e6730e4019e90fcb81c92ad59f061955890d691b7d111637d3f8d3dab'),('security','0f0e93aad6be0493820b55af9b9cbc14993f9f17b11f38ba6208fc0bab4ca78c')]:
        raw=(root/(kind+'.xz')).read_bytes()
        if hashlib.sha256(raw).hexdigest()!=hashed:raise ValueError(kind)
        for entry in lzma.decompress(raw).decode().split('\n\n'):
            p=dict(x.split(': ',1) for x in entry.splitlines() if x and x[0]!=' ' and ': ' in x)
            if 'Package' not in p:continue
            name=p['Package']
            if name in index and p['Version']==index[name]['Version']:continue
            if kind=='security' and name in index and name!='firefox-esr':
                # Stable packages supersede older entries in the security archive.
                def key(s):return tuple(map(int,re.findall('[0-9]+',s)))
                if key(index[name]['Version'])>=key(p['Version']):continue
            p['base']='debian' if kind=='main' else 'debian-security'
            index[name]=p
    request="""firefox-esr xvfb xkb-data x11-xkb-utils libxtst6 libx11-6 libnss3 libdbus-glib-1-2
        libgdk-pixbuf-2.0-0 libgtk-3-0t64 libasound2t64 libgl1 libegl1 libxcb-shm0 libxcb1
        fontconfig fontconfig-config libfontconfig1 ca-certificates
        libxrender1 libxdamage1 libxfixes3 libxext6 libxrandr2 libxi6 libxcomposite1 libxss1
        busybox-static linux-image-6.12.122+deb13-arm64 libgdk-pixbuf2.0-common xserver-common
        libxcursor1 libxinerama1 libxkbcommon0 libxt6t64 libxkbfile1 shared-mime-info
        gsettings-desktop-schemas libglib2.0-bin libglib2.0-data hicolor-icon-theme zlib1g libpci3 libvulkan1 curl""".split()
    selected={}
    while request:
        name=request.pop()
        if name in selected:continue
        p=index[name]
        selected[name]=dict(version=p['Version'],sha256=p['SHA256'],bytes=int(p['Size']),path=p['base']+'/'+p['Filename'])
        if name.startswith('linux-image-') or name=='ca-certificates':continue
        for dep in (p.get('Depends','')+', '+p.get('Pre-Depends','')).split(','):
            token=dep.strip().split(' ')[0].split(':')[0]
            if token.startswith('lib') and token in index:request.append(token)
    lock.write_text(json.dumps(selected,indent=2,sort_keys=True)+'\n')
entries=json.loads(lock.read_text())
print(len(entries),'packages',sum(p['bytes'] for p in entries.values())>>20,'MiB',flush=True)
def valid(path,p):
    return path.is_file() and path.stat().st_size==p['bytes'] and hashlib.sha256(path.read_bytes()).hexdigest()==p['sha256']
def download(name):
    p=entries[name]
    f=cache/(name+'.deb')
    if valid(f,p):return
    if '--fetch' not in sys.argv:raise ValueError('Missing package '+name)
    tmp=f.with_suffix('.part')
    for server in ('deb.debian.org','ftp.debian.org' if p['path'].startswith('debian/') else 'security.debian.org'):
        ret=subprocess.call(['curl','--retry','2','--max-time','160','--silent','--show-error','--fail','--location','--proto','=https','https://'+server+'/'+p['path'],'-o',str(tmp)])
        if not ret and valid(tmp,p):
            tmp.replace(f);print('verified',name,flush=True);return
    raise ValueError('Failed '+name)
if '--index' not in sys.argv:
    with concurrent.futures.ThreadPoolExecutor(max_workers=7) as pool:
        list(pool.map(download,entries))
    print('All packages verified')
