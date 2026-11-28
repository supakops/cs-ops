#!/usr/bin/env python3
"""Checks that every file listed in release/manifest.txt exists with the right size and SHA-256.
Run it before publishing:  python3 tools/release/verify_release.py release"""
import hashlib, sys
from pathlib import Path

root = Path(sys.argv[1] if len(sys.argv) > 1 else 'release')
lines = (root / 'manifest.txt').read_text(encoding='utf-8').splitlines()
base, bad, n = root / 'files', 0, 0
for line in lines:
    parts = line.split(' ')
    if parts[0] in ('file', 'launcher'):
        sha, size, rel = parts[1], int(parts[2]), parts[3]
        p = (base / rel) if parts[0] == 'file' else (root / rel)
        n += 1
        if not p.is_file():
            print('MISSING', rel); bad += 1; continue
        data = p.read_bytes()
        if len(data) != size or hashlib.sha256(data).hexdigest() != sha:
            print('MISMATCH', rel); bad += 1
print('%d entries checked, %d problem(s)' % (n, bad))
sys.exit(1 if bad else 0)
