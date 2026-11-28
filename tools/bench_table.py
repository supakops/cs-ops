#!/usr/bin/env python3
"""Summarise a jumptest run (tools/bench_cfg.py) from engine.log: one markdown table per series.

Usage: bench_table.py engine.log

Columns per fps step (server-side measurements, sv_movestats):
  cmd      average duration of the commands the server ran
  apex     standing jump apex
  chain    stabilised apex of chained (wheel) jumps = median of the last 3
  accel    first ground acceleration 0 -> 250 u/s (time / distance)
  brake    first braking 250 -> 0 (time / distance)
  runjump  running jump distance
  strafe   strafe jump: distance / landing speed
  fire     fastest fire (Glock taps): shots / average interval
  auto     AK-47 held 2.5 s: shots / average interval / view punch at each shot (avg-max)
  pred     prediction errors (network series): errors / max
"""
import re
import statistics
import sys

series = []  # list of (name, {fps: row})
cur = None
fps = None
section = None


def new_row():
    return {k: [] for k in ('stand', 'chain', 'accel', 'brake', 'run', 'strafe', 'fire', 'auto', 'msec', 'pred')}


for raw in open(sys.argv[1], encoding='latin-1'):
    line = raw.strip()
    m = re.search(r'##### (.*?) #####', line)
    if m:
        cur = (m.group(1), {})
        series.append(cur)
        fps = None
        continue
    m = re.search(r'=== jumptest fps_max (\d+)', line)
    if m and cur:
        fps = int(m.group(1))
        cur[1][fps] = new_row()
        section = 'stand'
        continue
    if cur is None or fps is None:
        continue
    m = re.match(r'.*--- (\w+)', line)
    if m and not line.startswith(('sv_', 'jumpstats', 'movestats')):
        section = m.group(1)
        continue
    r = cur[1][fps]
    m = re.search(r'sv_jump: (\w+) apex ([\d.]+) u, air (\d+) ms, dist ([\d.]+) u, dz ([-\d.]+) u, speed ([\d.]+) u/s, \d+ cmds of ([\d.]+) ms', line)
    if m:
        kind, apex, dist, dz, speed, ms = m.group(1), float(m.group(2)), float(m.group(4)), float(m.group(5)), float(m.group(6)), float(m.group(7))
        r['msec'].append(ms)
        if kind != 'jump' or abs(dz) > 0.5:
            continue
        if section in ('stand', 'chained') and dist < 1:
            r['stand' if section == 'stand' else 'chain'].append(apex)
        elif section == 'runjump' and dist > 50:
            r['run'].append(dist)
        elif section == 'strafe' and dist > 50:
            r['strafe'].append((dist, speed))
        continue
    m = re.search(r'sv_move: (accel|brake) ([\d.]+) -> ([\d.]+) u/s in (\d+) ms, ([\d.]+) u, \d+ cmds of ([\d.]+) ms', line)
    if m:
        kind, t, d, ms = m.group(1), int(m.group(4)), float(m.group(5)), float(m.group(6))
        v = max(float(m.group(2)), float(m.group(3)))  # top speed: target for accel, start for brake
        r['msec'].append(ms)
        if section == 'move':
            if kind == 'accel' and v > 240:
                r['accel'].append((t, d))
            elif kind == 'brake' and v > 240:
                r['brake'].append((t, d))
        continue
    m = re.search(r'sv_fire: events/(\w+)\.sc (\d+) shots in (\d+) ms, avg interval ([\d.]+) ms(?:, punch avg ([\d.]+) max ([\d.]+) deg)?', line)
    if m:
        entry = (int(m.group(2)), float(m.group(4)), float(m.group(5) or 0), float(m.group(6) or 0))
        r['auto' if m.group(1) == 'ak47' else 'fire'].append(entry)
        continue
    m = re.search(r'predstats: (\d+) server frames, (\d+) errors .*max ([\d.]+) u\), (\d+) teleports', line)
    if m:
        r['pred'].append((int(m.group(1)), int(m.group(2)), float(m.group(3))))


def fmt(v, f):
    return f(v) if v else '—'


for name, rows in series:
    print(f'### {name}\n')
    print('| fps | cmd | apex | enchaîné | accélération | freinage | saut en course | strafe (dist / vitesse) | Glock (tirs / intervalle) | AK-47 (tirs / intervalle / recul moy.-max) | prédiction |')
    print('|---|---|---|---|---|---|---|---|---|---|---|')
    for f in sorted(rows):
        r = rows[f]
        ms = statistics.mean(r['msec']) if r['msec'] else 0
        chain = statistics.median(r['chain'][-3:]) if len(r['chain']) >= 3 else None
        frames = sum(p[0] for p in r['pred'])
        errs = sum(p[1] for p in r['pred'])
        pmax = max((p[2] for p in r['pred']), default=0)
        print('| %d | %.2f ms | %s | %s | %s | %s | %s | %s | %s | %s | %s |' % (
            f, ms,
            fmt(r['stand'], lambda v: '%.2f u' % statistics.median(v)),
            '%.2f u' % chain if chain else '—',
            fmt(r['accel'], lambda v: '%d ms / %.1f u' % v[0]),
            fmt(r['brake'], lambda v: '%d ms / %.1f u' % v[0]),
            fmt(r['run'], lambda v: '%.1f u' % v[0]),
            fmt(r['strafe'], lambda v: '%.1f u / %.1f u/s' % v[0]),
            fmt([x for x in r['fire'] if x[0] > 3], lambda v: '%d / %.2f ms' % v[0][:2]),
            fmt([x for x in r['auto'] if x[0] > 3], lambda v: '%d / %.2f ms / %.2f–%.2f°' % v[0]),
            ('%d err. / %d (max %.2f u)' % (errs, frames, pmax)) if r['pred'] else '—'))
    print()
