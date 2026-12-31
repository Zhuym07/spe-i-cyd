"""Prepare a compatible V19 app release in a disposable checkout."""
from pathlib import Path
import re
import sys

def revision(v):
    if not re.fullmatch(r'19\.(0|[1-9][0-9]?)\.(0|[1-9][0-9]?)', v):
        raise ValueError('Expected 19.x.y, minor and patch in 0..99')
    major, minor, patch = map(int, v.split('.'))
    return major*10000 + minor*100 + patch

def prepare(version):
    new = revision(version)
    src = Path('tools/sign.mjs').read_text(encoding='utf8')
    old = re.search(r"version='([0-9.]+)'", src)[1]
    if new <= revision(old):
        raise ValueError('Version must increase')
    edits = {}
    for name in ('firmware/src/about.h','tools/sign.mjs','tools/release.py',
                 'tools/app.js','site/index.html','README.md'):
        text = Path(name).read_text(encoding='utf8')
        if name == 'README.md':
            updated = text.replace('| V'+old+'，', '| V'+version+'，',1)
        else:
            updated = text.replace(old, version)
        if name == 'tools/sign.mjs':
            updated = updated.replace('revision='+str(revision(old)), 'revision='+str(new))
        if updated == text:
            raise ValueError('Stale version in '+name)
        edits[name] = updated
    for name, text in edits.items():
        Path(name).write_text(text,encoding='utf8')

if __name__ == '__main__':
    prepare(sys.argv[1])
