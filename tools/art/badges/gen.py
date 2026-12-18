"""CS:OPS streak badges: 8 tiers (128x128 PNG), a shine sprite sheet and glow images."""
import cairocffi as cairo, math, os, sys

S = 128
OUT = sys.argv[1] if len(sys.argv) > 1 else "out"
os.makedirs(OUT, exist_ok=True)

def hexc(h, a=1.0):
    h = h.lstrip('#')
    return (int(h[0:2], 16) / 255, int(h[2:4], 16) / 255, int(h[4:6], 16) / 255, a)

def shield(cr, s=1.0, cx=64, cy=66):
    # angular shield: flat top with cut corners, straight sides, pointed bottom
    pts = [(-30, -40), (30, -40), (38, -32), (38, 6), (0, 44), (-38, 6), (-38, -32)]
    cr.new_path()
    for i, (x, y) in enumerate(pts):
        X, Y = cx + x * s, cy + y * s
        (cr.move_to if i == 0 else cr.line_to)(X, Y)
    cr.close_path()

def lingrad(c0, c1, y0=24, y1=112):
    g = cairo.LinearGradient(0, y0, 0, y1)
    g.add_color_stop_rgba(0, *hexc(c0)); g.add_color_stop_rgba(1, *hexc(c1))
    return g

def crosshair(cr, col, r=13, cx=64, cy=62, w=3.0):
    cr.set_source_rgba(*col); cr.set_line_width(w)
    cr.arc(cx, cy, r, 0, 2 * math.pi); cr.stroke()
    for a in range(4):
        ang = a * math.pi / 2
        cr.move_to(cx + math.cos(ang) * (r - 6), cy + math.sin(ang) * (r - 6))
        cr.line_to(cx + math.cos(ang) * (r + 7), cy + math.sin(ang) * (r + 7))
    cr.stroke()
    cr.arc(cx, cy, 2.2, 0, 2 * math.pi); cr.fill()

def star(cr, cx, cy, r, col, points=5):
    cr.new_path()
    for i in range(points * 2):
        rr = r if i % 2 == 0 else r * 0.45
        a = -math.pi / 2 + i * math.pi / points
        (cr.move_to if i == 0 else cr.line_to)(cx + math.cos(a) * rr, cy + math.sin(a) * rr)
    cr.close_path(); cr.set_source_rgba(*col); cr.fill()

def gem(cr, cx, cy, r, c0, c1):
    pts = [(0, -r), (r * 0.8, -r * 0.2), (0, r), (-r * 0.8, -r * 0.2)]
    cr.new_path()
    for i, (x, y) in enumerate(pts):
        (cr.move_to if i == 0 else cr.line_to)(cx + x, cy + y)
    cr.close_path()
    g = cairo.LinearGradient(cx - r, cy - r, cx + r, cy + r)
    g.add_color_stop_rgba(0, *hexc(c0)); g.add_color_stop_rgba(1, *hexc(c1))
    cr.set_source(g); cr.fill_preserve()
    cr.set_source_rgba(1, 1, 1, 0.55); cr.set_line_width(1.2); cr.stroke()
    cr.move_to(cx - r * 0.8, cy - r * 0.2); cr.line_to(cx + r * 0.8, cy - r * 0.2)
    cr.move_to(cx, cy - r); cr.line_to(cx - r * 0.3, cy - r * 0.2); cr.line_to(cx, cy + r)
    cr.set_source_rgba(1, 1, 1, 0.35); cr.set_line_width(1); cr.stroke()

def laurel(cr, col, side):
    # leaves along an arc on one side of the shield
    for i in range(6):
        t = 0.15 + i * 0.13
        a = math.pi * (0.62 + t * 0.55)
        cx = 64 + side * (-math.cos(a)) * 50
        cy = 70 + math.sin(a) * 48 - 20
        cr.save(); cr.translate(cx, cy); cr.rotate(side * (a - math.pi))
        cr.scale(1, 0.45); cr.arc(0, 0, 7, 0, 2 * math.pi); cr.restore()
        cr.set_source_rgba(*col); cr.fill()

def wing(cr, side, c0, c1):
    cr.save(); cr.translate(64, 62); cr.scale(side, 1)
    for k in range(4):
        cr.new_path()
        y = -26 + k * 11
        cr.move_to(34, y); cr.curve_to(48, y - 8, 58, y - 4 - k * 2, 62 - k * 4, y + 2)
        cr.curve_to(54, y + 6, 44, y + 8, 34, y + 9)
        cr.close_path()
        g = cairo.LinearGradient(34, 0, 62, 0)
        g.add_color_stop_rgba(0, *hexc(c0)); g.add_color_stop_rgba(1, *hexc(c1, 0.85))
        cr.set_source(g); cr.fill()
    cr.restore()

def crown(cr, c0, c1):
    cr.new_path()
    pts = [(-18, -46), (-18, -58), (-9, -51), (0, -63), (9, -51), (18, -58), (18, -46)]
    for i, (x, y) in enumerate(pts):
        (cr.move_to if i == 0 else cr.line_to)(64 + x, 66 + y + 4)
    cr.close_path()
    g = lingrad(c0, c1, 2, 24); cr.set_source(g); cr.fill_preserve()
    cr.set_source_rgba(0, 0, 0, 0.35); cr.set_line_width(1); cr.stroke()
    for x in (-9, 0, 9):
        cr.arc(64 + x, 66 - 52 + (x == 0) * -6 + 4, 1.8, 0, 2 * math.pi)
        cr.set_source_rgba(*hexc('#ff3b4f')); cr.fill()

TIERS = {
    # body top, body bottom, rim, emblem color
    2: ('#d9965a', '#6e3f1b', '#4a2a10', '#ffe0c0'),
    3: ('#f4f7fa', '#7d8995', '#4b5560', '#ffffff'),
    4: ('#ffe680', '#b37a10', '#6e4a05', '#fff6d0'),
    5: ('#e8fffb', '#5aa9a3', '#2d6a66', '#ffffff'),
    6: ('#a8f4ff', '#1f6fd0', '#103a78', '#ffffff'),
    7: ('#ff7aa0', '#6a0f45', '#3a0626', '#ffe6f0'),
    8: ('#3a3446', '#0d0b12', '#e8b931', '#ffd75a'),
}

def badge(tier):
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, S, S)
    cr = cairo.Context(surf)
    if tier == 1:
        # silhouette: the shape only
        shield(cr); cr.set_source_rgba(*hexc('#1a222c', 0.55)); cr.fill_preserve()
        cr.set_source_rgba(*hexc('#8592a0', 0.9)); cr.set_line_width(3); cr.set_dash([6, 4]); cr.stroke()
        cr.set_dash([])
        crosshair(cr, hexc('#8592a0', 0.6), w=2.2)
        return surf
    top, bot, rim, emb = TIERS[tier]
    if tier >= 7:
        wing(cr, 1, '#fff1c2' if tier == 8 else '#ffd0e0', '#e8b931' if tier == 8 else '#c2386e')
        wing(cr, -1, '#fff1c2' if tier == 8 else '#ffd0e0', '#e8b931' if tier == 8 else '#c2386e')
    if tier >= 4:
        lc = hexc('#e8b931') if tier in (4, 8) else (hexc('#bfe9ff') if tier == 6 else hexc('#ffffff', 0.85) if tier == 5 else hexc('#ff9cc0'))
        if tier < 7:
            laurel(cr, lc, 1); laurel(cr, lc, -1)
    # drop shadow
    cr.save(); cr.translate(0, 3); shield(cr); cr.set_source_rgba(0, 0, 0, 0.45); cr.fill(); cr.restore()
    # rim then body
    shield(cr, 1.0); cr.set_source(lingrad(rim, rim)); cr.fill()
    if tier == 8:
        shield(cr, 1.0); cr.set_source(lingrad('#fff0a8', '#8a5d06')); cr.fill()
    shield(cr, 0.86); cr.set_source(lingrad(top, bot)); cr.fill()
    # bevel highlight on the upper half
    cr.save(); shield(cr, 0.86); cr.clip()
    g = cairo.LinearGradient(0, 20, 0, 70)
    g.add_color_stop_rgba(0, 1, 1, 1, 0.45 if tier != 8 else 0.12); g.add_color_stop_rgba(1, 1, 1, 1, 0)
    cr.rectangle(0, 0, S, 64); cr.set_source(g); cr.fill(); cr.restore()
    if tier >= 5:
        shield(cr, 0.74); cr.set_source_rgba(*hexc(emb, 0.35)); cr.set_line_width(1.4); cr.stroke()
    # emblem
    if tier >= 6:
        gem(cr, 64, 62, 15, '#ffffff' if tier == 6 else ('#ffb3c8' if tier == 7 else '#ff6b6b'),
            '#3fa8ff' if tier == 6 else ('#a0124e' if tier == 7 else '#7a0010'))
        crosshair(cr, hexc(emb, 0.85), r=21, w=2.0)
    else:
        crosshair(cr, hexc(emb, 0.95), w=3.0)
    # stars
    nstars = {5: 1, 6: 2, 7: 3, 8: 3}.get(tier, 0)
    xs = {1: [64], 2: [55, 73], 3: [50, 64, 78]}.get(nstars, [])
    for x in xs:
        star(cr, x, 96 if x != 64 or nstars == 1 else 99, 5.5, hexc(emb))
    if tier == 8:
        crown(cr, '#fff3b0', '#c98a0c')
    return surf

def glow(color):
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, S, S)
    cr = cairo.Context(surf)
    g = cairo.RadialGradient(64, 64, 10, 64, 64, 64)
    g.add_color_stop_rgba(0, *hexc(color, 0.85)); g.add_color_stop_rgba(0.5, *hexc(color, 0.35)); g.add_color_stop_rgba(1, *hexc(color, 0))
    cr.set_source(g); cr.paint()
    return surf

def shine_sheet(frames=16):
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, S * frames, S)
    cr = cairo.Context(surf)
    for f in range(frames):
        cr.save(); cr.translate(S * f, 0)
        shield(cr, 0.86); cr.clip()
        pos = -40 + (S + 80) * f / (frames - 1)
        cr.translate(pos, 0); cr.rotate(math.radians(25))
        g = cairo.LinearGradient(-14, 0, 14, 0)
        g.add_color_stop_rgba(0, 1, 1, 1, 0); g.add_color_stop_rgba(0.5, 1, 1, 1, 0.7); g.add_color_stop_rgba(1, 1, 1, 1, 0)
        cr.rectangle(-14, -80, 28, 260); cr.set_source(g); cr.fill()
        cr.restore()
    return surf

def sparkle():
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, 32, 32)
    cr = cairo.Context(surf)
    g = cairo.RadialGradient(16, 16, 0, 16, 16, 16)
    g.add_color_stop_rgba(0, 1, 1, 0.9, 0.9); g.add_color_stop_rgba(1, 1, 1, 0.9, 0)
    cr.set_source(g); cr.arc(16, 16, 16, 0, 2 * math.pi); cr.fill()
    cr.set_source_rgba(1, 1, 1, 1)
    cr.move_to(16, 1); cr.line_to(18, 14); cr.line_to(31, 16); cr.line_to(18, 18)
    cr.line_to(16, 31); cr.line_to(14, 18); cr.line_to(1, 16); cr.line_to(14, 14); cr.close_path(); cr.fill()
    return surf

for t in range(1, 9):
    badge(t).write_to_png(f"{OUT}/badge_{t}.png")
glow('#ff4f8b').write_to_png(f"{OUT}/badge_glow_7.png")
glow('#ffc93c').write_to_png(f"{OUT}/badge_glow_8.png")
glow('#5ad0ff').write_to_png(f"{OUT}/badge_glow_6.png")
shine_sheet().write_to_png(f"{OUT}/badge_shine.png")
sparkle().write_to_png(f"{OUT}/badge_sparkle.png")
print("ok")
