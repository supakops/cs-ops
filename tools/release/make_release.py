#!/usr/bin/env python3
"""Builds the update folder read by the CS:OPS launcher (CSOPS.exe).

  python3 make_release.py --game ../../game --out ../../release --version 0.6.0 [--notes notes.txt] [--notes-fr notes_fr.txt] [--launcher CSOPS.exe]

Output:
  <out>/manifest.txt     list of the files with their SHA-256 (read by the launcher)
  <out>/files/<path>     the client files, same tree as game\\
  <out>/CSOPS.exe       the launcher (it updates itself from it)
Publish <out> as-is: in a public Git repository (the launcher reads
https://raw.githubusercontent.com/<owner>/<repo>/main/release/manifest.txt)
or any web server / shared folder.
"""
import argparse, fnmatch, hashlib, os, shutil, sys
from pathlib import Path

def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()

def match(rel, pat):
    # fnmatch where "**" spans folders and "*" does not
    import re
    rx = ''
    i = 0
    while i < len(pat):
        if pat.startswith('**/', i): rx += '(?:.*/)?'; i += 3
        elif pat.startswith('**', i): rx += '.*'; i += 2
        elif pat[i] == '*': rx += '[^/]*'; i += 1
        elif pat[i] == '?': rx += '[^/]'; i += 1
        else: rx += re.escape(pat[i]); i += 1
    return re.fullmatch(rx, rel) is not None

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--version', required=True)
    ap.add_argument('--list', default=str(Path(__file__).with_name('files.txt')))
    ap.add_argument('--notes')
    ap.add_argument('--notes-fr', help='French release notes (notefr lines, launcher 1.6+)')
    ap.add_argument('--launcher')
    a = ap.parse_args()

    game, out = Path(a.game), Path(a.out)
    inc, exc = [], []
    for line in open(a.list, encoding='utf-8'):
        line = line.strip()
        if not line or line.startswith('#'): continue
        (exc if line.startswith('!') else inc).append(line.lstrip('!'))

    allfiles = sorted(p.relative_to(game).as_posix() for p in game.rglob('*') if p.is_file())
    chosen = [r for r in allfiles if any(match(r, p) for p in inc) and not any(match(r, p) for p in exc)]
    missing = [p for p in inc if '*' not in p and p not in chosen]
    if missing:
        sys.exit('missing in %s: %s' % (game, ', '.join(missing)))
    for r in chosen:
        if ' ' in r: sys.exit('no spaces allowed in paths: ' + r)

    files = out / 'files'
    files.mkdir(parents=True, exist_ok=True)
    keep = set()
    lines = ['cstest-manifest 1', 'version ' + a.version, 'base files/']
    if a.launcher:
        shutil.copy2(a.launcher, out / 'CSOPS.exe')
        lines.append('launcher %s %d CSOPS.exe' % (sha256(out / 'CSOPS.exe'), (out / 'CSOPS.exe').stat().st_size))
    total = 0
    for r in chosen:
        src, dst = game / r, files / r
        dst.parent.mkdir(parents=True, exist_ok=True)
        if not dst.exists() or sha256(dst) != sha256(src):
            shutil.copy2(src, dst)
        keep.add(dst.resolve())
        size = src.stat().st_size
        total += size
        lines.append('file %s %d %s' % (sha256(dst), size, r))
    # stale files from older releases
    for p in sorted(files.rglob('*'), reverse=True):
        try:
            if p.is_file() and p.resolve() not in keep: p.unlink()
            elif p.is_dir() and not any(p.iterdir()): p.rmdir()
        except OSError as e:
            print('warning: could not remove stale %s (%s): publish from a clean folder' % (p, e))
    if a.notes:
        for n in open(a.notes, encoding='utf-8').read().splitlines():
            lines.append(('note ' + n).rstrip())
    if a.notes_fr:
        for n in open(a.notes_fr, encoding='utf-8').read().splitlines():
            lines.append(('notefr ' + n).rstrip())
    (out / 'manifest.txt').write_text('\n'.join(lines) + '\n', encoding='utf-8', newline='\n')
    print('%d files, %.1f MB -> %s' % (len(chosen), total / 1048576, out))

if __name__ == '__main__':
    main()
