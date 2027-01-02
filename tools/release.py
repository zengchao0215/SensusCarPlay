#!/usr/bin/env python3
"""The release of this version for Homebrew (klusekP/SensusCarPlay). GitHub runs it; it changes nothing on GitHub by itself.

  release.py check                         the version is the same everywhere and README.homebrew.md has English notes for it
  release.py new <homebrew> <tag>          stops unless the tag is v and the version, and app.conf is newer than what that folder has; prints the version
  release.py make <homebrew> <package> <repo-tool.py>
                                           puts package, notes and a copy of the source into that folder

<homebrew> is a checkout of klusekP/SensusCarPlay, <package> what build.py has left in out/package."""
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parent.parent
APP = '0x000000E9'
NOTES = 'README.homebrew.md'
# What the notes link to, for the same place in the other repository
DOCS = ['docs/live-tile.md', 'docs/live-tile-setting.png', 'docs/driver-display.md', 'docs/driver-display-settings.png', 'docs/driver-display-chosen.png',
        'docs/driver-display-below.png', 'docs/driver-display-connected.png',
        'docs/settings.md', 'docs/settings-general.png', 'docs/settings-driver-display-only.png', 'docs/settings-test.png']
# What the copy of the source consists of
FOLDERS = ['src', 'qml', 'tests', 'third_party', 'host', 'tools', 'ihu']
FILES = ['build.py', 'icon.py', 'arrows.py', 'preview.py', 'app.conf', 'LICENSE', 'LICENSE-host.txt', 'LICENSE-sdk.txt', 'NOTICE.txt']


def text(name):
    return (root/name).read_text(encoding='utf-8')


def version():
    conf = text('app.conf')
    code = re.search(r'^Version\s*=\s*(\d+)', conf, re.M)
    name = re.search(r'^VersionName\s*=\s*(\d+\.\d+\.\d+(?:-[a-z]+)?)\s*(?:;.*)?$', conf, re.M)
    if not code or not name:
        sys.exit('app.conf: no Version or VersionName')
    return int(code[1]), name[1]


def title(name):
    notes = text(NOTES)
    found = re.search(rf'^## {re.escape(name)} • ([^\n]+)\n(.*?)(?=^## |^Source code: |\Z)', notes, re.M | re.S)
    if not found or not found[2].strip():
        sys.exit(f'{NOTES}: no section "## {name} • <title>" with notes')
    return found[1].strip()


def check():
    name = version()[1]
    title(name)
    polish = [n for n, line in enumerate(text(NOTES).splitlines(), 1) if re.search('[ąćęłńóśźżĄĆĘŁŃÓŚŹŻ]', line)]
    if polish:
        sys.exit(f'{NOTES}: not in English, line {polish[0]}')
    for file, said in (('src/receiver.cpp', name), ('src/bluetooth.cpp', name), ('qml/main.qml', name.replace('-', ' '))):
        if said not in text(file):
            sys.exit(f'{file} does not say {said}')
    for file in re.findall(r'\]\((docs/[^)#]+)', text(NOTES)) + DOCS:
        if file not in DOCS or not (root/file).is_file():
            sys.exit(f'{file} is missing, or not in DOCS')
    print(f'{name}: good')


def published(repo):
    apps = [a for a in json.loads((repo/'spappstore.json').read_text(encoding='utf-8'))['apps'] if a['id'].lower() == APP.lower()]
    return apps[0]['versionCode'] if apps else 0


def make(repo, package, tool):
    code, name = version()
    check()
    built = (package/'ManifestFile.ini').read_bytes()
    built = built.decode('utf-16' if built[:2] in (b'\xff\xfe', b'\xfe\xff') else 'utf-8', 'replace')
    if name not in built:
        sys.exit(f'{package} is not {name}')
    for action in (['add', repo, package, '--ihu', '3.1,3.2'], ['check', repo]):
        subprocess.check_call([sys.executable, str(tool), *map(str, action)])
    if published(repo) != code:
        sys.exit(f'{repo} does not have version {code} now')
    source = repo/'source'
    shutil.rmtree(source, ignore_errors=True)
    source.mkdir()
    for folder in FOLDERS:
        shutil.copytree(root/folder, source/folder, ignore=shutil.ignore_patterns('__pycache__', '*.pyc', '.DS_Store'))
    for file in FILES:
        shutil.copy(root/file, source)
    shutil.copy(root/NOTES, repo/'README.md')
    (repo/'docs').mkdir(exist_ok=True)
    for file in DOCS:
        shutil.copy(root/file, repo/file)


if __name__ == '__main__':
    what, args = (sys.argv[1:2] or [''])[0], [Path(a).resolve() for a in sys.argv[2:]]
    if what == 'check' and not args:
        check()
    elif what == 'new' and len(args) == 2:
        code, name = version()
        if sys.argv[3] != f'v{name}':
            sys.exit(f'The tag is {sys.argv[3]}, but app.conf says {name}: it has to be v{name}')
        if code <= published(args[0]):
            sys.exit(f'{name} (Version {code}) is not newer than what Homebrew has: raise both in app.conf')
        print(f'version={name}\ntitle={name}: {title(name)}')
    elif what == 'make' and len(args) == 3:
        make(*args)
    else:
        sys.exit(__doc__)
