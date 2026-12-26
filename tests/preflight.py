"""Offline checks of the Git index. Print paths and reasons, never file contents."""
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'vm'))
from check import PIN

TEXT = {'.c', '.h', '.inc', '.S', '.ld', '.zig', '.py', '.sh', '.command', '.md',
        '.txt', '.js', '.json', '.conf', '.html', '.dts', '.plist', '.metal', '.mm', '.m'}
FONTS = {'assets/inter/Inter-Regular.woff2', 'assets/inter/Inter-SemiBold.woff2'}
EXEC = {'Run Kite ARM64.command', 'Back up Kite.command', 'build.sh', 'release.sh',
        'host/macos/device.sh', 'host/macos/wifi.sh', 'guest/build.sh', 'tests/source.sh'}
SECRET = re.compile(rb'-----BEGIN [A-Z0-9 ]*PRIVATE KEY-----|'
                    rb'(?:github_pat_|gh[pousr]_|sk-|AKIA|xox[bpars]-)[a-zA-Z0-9_-]{16,}|'
                    rb'https?://[^/\s@]+:[^/\s@]+@')


def git(*args):
    return subprocess.check_output(['git', *args], cwd=ROOT)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check(name, mode, data):
    path = PurePosixPath(name)
    require(mode in ('100644', '100755'), 'expected regular source file')
    require(name not in EXEC or mode == '100755', 'missing execute permission')
    require(path.parts[0] not in {'build', 'runtime', 'model', 'checks'}
            and 'Session' not in path.parts and not name.startswith('vm/release.'),
            'local build or profile file')
    if name in FONTS:
        require(data.startswith(b'wOF2'), 'invalid Inter font')
        return
    if name == 'vm/development-public.pem':
        require(hashlib.sha256(data).hexdigest() == PIN, 'unexpected preview public key')
        return
    if name == 'LICENSE':
        # https://www.gnu.org/licenses/agpl-3.0.txt
        require(hashlib.sha256(data).hexdigest() ==
                '0d96a4ff68ad6d4b6f1f30f713b18d5184912ba8dd389f86aa7710db079abcb0',
                'expected the unmodified GNU AGPLv3 text')
        return
    require(name in {'.gitignore', 'browser/init'} or path.suffix in TEXT, 'review file type')
    require(not SECRET.search(data), 'possible credential')
    require(b'\0' not in data, 'binary in source tree')
    text = data.decode('utf-8')
    if name in {'README.md', 'Portable.md'}:
        require('AGPL-3.0-only' in text and '](LICENSE)' in text, 'missing Kite licence notice')
    if path.suffix == '.py':
        compile(text, name, 'exec')
    if path.suffix == '.json':
        obj = json.loads(text)
        if name == 'guest/packages.json':
            require('firefox-esr' in obj and any(p.startswith('linux-image-') for p in obj),
                    'missing ARM64 guest components')
            for item in obj.values():
                require(item['path'].endswith(('_arm64.deb', '_all.deb'))
                        and re.fullmatch('[0-9a-f]{64}', item['sha256']) and item['bytes'] > 0,
                        'unexpected guest target or missing package pin')


def main():
    require(Path(git('rev-parse', '--show-toplevel').decode().strip()).resolve() == ROOT,
            'run in the ARM64 Git checkout')
    seen = set()
    for item in git('ls-files', '--stage', '-z').split(b'\0'):
        if not item:
            continue
        fields, raw = item.split(b'\t', 1)
        name = raw.decode()
        mode, oid, stage = fields.decode().split()
        try:
            require(stage == '0', 'unresolved merge')
            require(int(git('cat-file', '-s', oid)) <= 4 * 1024 * 1024, 'unexpected large file')
            check(name, mode, git('cat-file', 'blob', oid))
        except (ValueError, SyntaxError, KeyError, TypeError) as e:
            raise SystemExit(f'{name}: {e}' if type(e) is ValueError else f'{name}: invalid source data')
        seen.add(name)
    require(EXEC | FONTS | {'guest/packages.json', 'vm/development-public.pem',
                            'LICENSE', 'README.md', 'Portable.md'} <= seen,
            'incomplete ARM64 checkout')
    print(f'PASS  {len(seen)} indexed paths, file modes, package targets and credential patterns')


if __name__ == '__main__':
    main()
