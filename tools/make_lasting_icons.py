"""Draws the small icons of the common lasting effects into assets/ui/lasting (needs Pillow). They are shown about 20 pixels wide, so every
icon is one bold shape on a dark tile. To add one, write a function that draws its shape in a 128 x 128 square and list it below."""
import math, os, sys
from PIL import Image, ImageDraw, ImageFilter
S, K = 128, 8                      # size, and how much finer it is drawn before it is scaled down
OUT = os.path.join(os.path.dirname(__file__), "..", "assets", "ui", "lasting")

class Pen:
    """Coordinates in icon pixels; `cut` takes away instead of adding."""
    def __init__(s): s.image = Image.new("L", (S * K, S * K)); s.d = ImageDraw.Draw(s.image)
    def poly(s, points, cut=False): s.d.polygon([(x * K, y * K) for x, y in points], fill=0 if cut else 255)
    def disc(s, x, y, r, cut=False): s.d.ellipse([(x - r) * K, (y - r) * K, (x + r) * K, (y + r) * K], fill=0 if cut else 255)
    def line(s, points, width, cut=False):
        s.d.line([(x * K, y * K) for x, y in points], fill=0 if cut else 255, width=round(width * K), joint="curve")
        for x, y in (points[0], points[-1]): s.disc(x, y, width / 2, cut)
    def arc(s, x, y, r, a, b, width):
        n = max(8, int(abs(b - a) / 4))
        s.line([(x + r * math.cos(math.radians(a + (b - a) * i / n)), y + r * math.sin(math.radians(a + (b - a) * i / n))) for i in range(n + 1)], width)

def drop(p, x, y, r):              # y is the middle of the round part
    tip, points = y - r * 2.25, []
    for i in range(41):
        t = i / 40
        points.append((x - r * math.sin(t * math.pi * .72) * t ** .55, tip + (y + .28 * r - tip) * t))
    p.poly(points + [(2 * x - a, b) for a, b in reversed(points)]); p.disc(x, y, r)
def star(p, x, y, r, waist=.36, turn=0):
    p.poly([(x + (r if i % 2 == 0 else r * waist) * math.sin(math.pi * i / 4 + turn), y - (r if i % 2 == 0 else r * waist) * math.cos(math.pi * i / 4 + turn)) for i in range(8)])
def chevron(p, x, y, dx, w=15, h=26): p.line([(x - dx, y - h), (x + dx, y), (x - dx, y + h)], w)

def bleed(p): drop(p, 52, 78, 25); drop(p, 92, 52, 14)
def slow(p): chevron(p, 47, 64, -15); chevron(p, 81, 64, -15)
def haste(p): chevron(p, 47, 64, 15); chevron(p, 81, 64, 15)
def stun(p): star(p, 64, 70, 34); star(p, 31, 38, 17); star(p, 98, 36, 14)
def lit(p):
    p.disc(64, 64, 20)
    for i in range(8):
        a = math.pi * i / 4
        p.line([(64 + 32 * math.cos(a), 64 + 32 * math.sin(a)), (64 + 44 * math.cos(a), 64 + 44 * math.sin(a))], 10)
def blind(p):
    up = [(16 + 96 * i / 40, 64 - 32 * math.sin(math.pi * i / 40)) for i in range(41)]
    p.poly(up + [(x, 128 - y) for x, y in reversed(up)]); p.disc(64, 64, 20, True); p.disc(64, 64, 11)
    p.line([(28, 102), (100, 26)], 22, True); p.line([(28, 102), (100, 26)], 9)
def boost(p):                      # a sword that points up
    p.poly([(64, 14), (75, 30), (75, 80), (53, 80), (53, 30)]); p.line([(38, 86), (90, 86)], 11); p.line([(64, 88), (64, 108)], 11); p.disc(64, 111, 8)
def listen(p):
    p.disc(38, 64, 11)
    for r in (28, 46, 64): p.arc(34, 64, r, -42, 42, 10)

def paper_cut(p):                  # a card on its edge, and the cut it left
    p.poly([(60, 14), (98, 28), (76, 88), (38, 74)]); p.line([(24, 104), (104, 104)], 9); p.poly([(24, 104), (64, 96), (104, 104), (64, 114)])
def widows_mark(p):                # a lantern under a veil
    p.arc(64, 26, 11, 0, 360, 7); p.poly([(64, 34), (92, 56), (108, 112), (88, 100), (84, 62), (44, 62), (40, 100), (20, 112), (36, 56)]); p.poly([(50, 68), (78, 68), (76, 100), (52, 100)]); p.line([(64, 68), (64, 100)], 5, True)

def snagged(p):                    # a hook that has caught a thread
    p.line([(20, 40), (108, 40)], 8); p.line([(76, 16), (76, 78)], 13); p.arc(55, 78, 21, 0, 180, 13); p.poly([(20, 84), (34, 52), (50, 82)])

def hollow_cut(p):                 # three open cuts
    for x, y, h in ((36, 60, 36), (66, 66, 44), (95, 72, 32)): p.poly([(x + h * .42, y - h), (x + 7, y + 3), (x - h * .42, y + h), (x - 7, y - 3)])

def leadlegs(p):                   # a boot with a weight on it
    p.poly([(42, 16), (72, 16), (72, 66), (104, 80), (104, 98), (42, 98)]); p.line([(24, 110), (108, 110)], 9)
def wired(p): p.poly([(74, 10), (32, 72), (58, 72), (48, 118), (96, 52), (69, 52)])
def deadhand(p):                   # a hand that doesn't shake
    for x, y in ((38, 44), (55, 28), (72, 24), (89, 34)): p.line([(x, y), (x + (64 - x) * .15, 74)], 13)
    p.poly([(32, 66), (96, 60), (92, 96), (78, 114), (50, 114)]); p.line([(24, 72), (44, 94)], 13); p.line([(40, 84), (88, 84)], 6, True)

def cold_neck(p):                  # eyes in the dark behind, and away from them
    for x, k in ((38, 1), (90, -1)): p.poly([(x - 22, 30 - 7 * k), (x + 22, 30 + 7 * k), (x + 10 * k, 46), (x - 12 * k, 42)])
    chevron(p, 47, 86, 14, 13, 22); chevron(p, 79, 86, 14, 13, 22)

def dread(p):                      # an eye that is wide open, with others around it
    up = [(10 + 108 * i / 40, 66 - 44 * math.sin(math.pi * i / 40) ** .8) for i in range(41)]
    p.poly(up + [(x, 132 - y) for x, y in reversed(up)]); p.disc(64, 66, 27, True); p.disc(64, 66, 20); p.poly([(64, 48), (70, 66), (64, 84), (58, 66)], True)
    for x, y in ((28, 24), (100, 24), (28, 108), (100, 108)): p.poly([(x - 14, y), (x, y - 7), (x + 14, y), (x, y + 7)])

def madness(p):                    # a spiral that winds into an eye
    p.line([(64 + (13 + 34 * i / 110) * math.cos(math.radians(i * 7 + 20)), 64 + (13 + 34 * i / 110) * math.sin(math.radians(i * 7 + 20))) for i in range(111)], 10); p.disc(64, 64, 9)

ICONS = {madness: (222, 188, 104), dread: (224, 72, 52), cold_neck: (226, 190, 124), leadlegs: (170, 132, 118), wired: (232, 190, 92), deadhand: (134, 160, 210), hollow_cut: (214, 178, 150), snagged: (190, 142, 226), paper_cut: (214, 96, 78), widows_mark: (186, 160, 204), bleed: (198, 74, 66), slow: (122, 160, 190), haste: (140, 184, 122), stun: (222, 190, 112), lit: (232, 184, 98), blind: (196, 196, 190), boost: (214, 142, 92), listen: (150, 178, 190)}

def make(draw, color):
    pen = Pen(); draw(pen)
    shape = pen.image.resize((S, S), Image.LANCZOS)
    tile = Image.new("L", (S * K, S * K)); ImageDraw.Draw(tile).rounded_rectangle([K, K, S * K - K, S * K - K], 26 * K, fill=255)
    tile = tile.resize((S, S), Image.LANCZOS)
    out = Image.new("RGBA", (S, S))
    for y in range(S):             # lighter towards the top, like the painted icons
        t = y / (S - 1)
        for x in range(S): out.putpixel((x, y), tuple(round(c * (.30 - .15 * t) + 9) for c in color) + (tile.getpixel((x, y)),))
    dark = Image.new("RGBA", (S, S), (6, 7, 10, 255)); dark.putalpha(shape.filter(ImageFilter.GaussianBlur(4)).point(lambda v: v * 3 // 4))
    top = Image.new("RGBA", (S, S))
    for y in range(S):
        t = y / (S - 1)
        for x in range(S): top.putpixel((x, y), tuple(min(255, round(c * (1.12 - .30 * t))) for c in color) + (shape.getpixel((x, y)),))
    out.alpha_composite(dark); out.alpha_composite(top)
    return out

os.makedirs(OUT, exist_ok=True)
for draw, color in ICONS.items():
    if len(sys.argv) < 2 or draw.__name__ in sys.argv[1:]: make(draw, color).save(os.path.join(OUT, draw.__name__ + ".png"), optimize=True)
