#!/usr/bin/env python3
"""Generate bench_flat.map: a closed, perfectly flat test hall for movement measurements.

Interior: X -3072..3072 (6144 u), Y -512..512 (1024 u), Z 0..512.
T spawn at the centre facing +X, CT spawn beside it, same orientation.
Lights every 768 u on two rows so the floor is evenly lit.
"""

X0, X1 = -3072, 3072
Y0, Y1 = -512, 512
Z0, Z1 = 0, 512
T = 64  # wall thickness

FLOOR = 'SandRoad'
WALL = 'SandCCrete'


def brush(mn, mx, tex):
    (x1, y1, z1), (x2, y2, z2) = mn, mx
    faces = [
        ((x1, y1, z1), (x1, y1 + 1, z1), (x1, y1, z1 + 1)),  # -X
        ((x1, y1, z1), (x1, y1, z1 + 1), (x1 + 1, y1, z1)),  # -Y
        ((x1, y1, z1), (x1 + 1, y1, z1), (x1, y1 + 1, z1)),  # -Z
        ((x2, y2, z2), (x2, y2 + 1, z2), (x2 + 1, y2, z2)),  # +Z
        ((x2, y2, z2), (x2 + 1, y2, z2), (x2, y2, z2 + 1)),  # +Y
        ((x2, y2, z2), (x2, y2, z2 + 1), (x2, y2 + 1, z2)),  # +X
    ]
    lines = ['{']
    for i, (a, b, c) in enumerate(faces):
        t = tex[i] if isinstance(tex, (list, tuple)) else tex
        pts = ' '.join('( %d %d %d )' % p for p in (a, b, c))
        lines.append('%s %s 0 0 0 1 1' % (pts, t))
    lines.append('}')
    return '\n'.join(lines)


brushes = [
    # floor (top face = SandRoad, others concrete)
    brush((X0 - T, Y0 - T, Z0 - T), (X1 + T, Y1 + T, Z0), [WALL, WALL, WALL, FLOOR, WALL, WALL]),
    # ceiling
    brush((X0 - T, Y0 - T, Z1), (X1 + T, Y1 + T, Z1 + T), WALL),
    # walls
    brush((X0 - T, Y0 - T, Z0), (X0, Y1 + T, Z1), WALL),
    brush((X1, Y0 - T, Z0), (X1 + T, Y1 + T, Z1), WALL),
    brush((X0, Y0 - T, Z0), (X1, Y0, Z1), WALL),
    brush((X0, Y1, Z0), (X1, Y1 + T, Z1), WALL),
]

ents = []
ents.append('{\n"classname" "worldspawn"\n"wad" "cs_dust.wad"\n"message" "bench_flat - movement test hall"\n%s\n}' % '\n'.join(brushes))
# spawns: player origin is the hull centre, standing hull is 72 u tall -> z = 36 + 1
# buy zone over the whole hall (both teams) so the bench can buy weapons anywhere
ents.append('{\n"classname" "func_buyzone"\n"team" "0"\n%s\n}' % brush((X0, Y0, Z0), (X1, Y1, Z1), 'AAATRIGGER'))
ents.append('{\n"classname" "info_player_deathmatch"\n"origin" "0 -128 37"\n"angle" "0"\n}')
ents.append('{\n"classname" "info_player_start"\n"origin" "0 256 37"\n"angle" "0"\n}')
for x in range(X0 + 384, X1, 768):
    for y in (-256, 256):
        ents.append('{\n"classname" "light"\n"origin" "%d %d 448"\n"_light" "255 240 220 120"\n}' % (x, y))

open('bench_flat.map', 'w').write('\n'.join(ents) + '\n')
print('entities:', len(ents))
