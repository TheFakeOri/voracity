#!/usr/bin/env python3
"""Puts the pictures of Ambrose Pell's abilities together: python3 tools/make_pell_icons.py FOLDER assets/ui
FOLDER holds horns, march, dash, portrait, great_organ and loose_bone.png, rendered from his models with nothing behind them. Needs pillow and numpy."""
import math
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

S = 1024                                                      # drawn large, saved at a quarter
C = S / 2


def ground(deep, light):
    """A dark enamel disc, lighter in the middle, with staves and grain."""
    y, x = np.mgrid[0:S, 0:S].astype(np.float32); r = np.hypot(x - C, y - C * .92) / (S * .42)
    k = np.clip(1 - r * .82, 0, 1)[..., None] ** 1.3
    a = np.array(deep) * (1 - k) + np.array(light) * k
    a *= 1 + .05 * np.random.default_rng(3).standard_normal((S, S, 1))
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).convert('RGBA'); d = ImageDraw.Draw(im, 'RGBA')
    for n in range(5): d.arc((-.35 * S, .18 * S + n * 46, 1.35 * S, 1.5 * S + n * 46), 200, 340, fill=(255, 226, 180, 26), width=5)
    m = Image.new('L', (S, S), 0); ImageDraw.Draw(m).ellipse((C - 418, C - 418, C + 418, C + 418), fill=255); im.putalpha(m); return im


def rim():
    """A keyboard bent into a ring between two bands of brass."""
    im = Image.new('RGBA', (S, S)); d = ImageDraw.Draw(im)
    d.ellipse((C - 500, C - 500, C + 500, C + 500), fill=(34, 24, 16, 255)); d.ellipse((C - 488, C - 488, C + 488, C + 488), fill=(150, 104, 48, 255)); d.ellipse((C - 474, C - 474, C + 474, C + 474), fill=(28, 21, 16, 255))
    n = 42
    for i in range(n):
        a = 360 / n * i - 90; d.pieslice((C - 468, C - 468, C + 468, C + 468), a + .5, a + 360 / n - .5, fill=(214 - 14 * (i % 3), 200 - 14 * (i % 3), 172 - 12 * (i % 3), 255))
    for i in range(n):
        if i % 7 in (2, 6): continue
        a = 360 / n * (i + 1) - 90; d.pieslice((C - 470, C - 470, C + 470, C + 470), a - 1.9, a + 1.9, fill=(22, 20, 22, 255))
    d.ellipse((C - 436, C - 436, C + 436, C + 436), fill=(28, 21, 16, 255)); d.ellipse((C - 430, C - 430, C + 430, C + 430), fill=(176, 126, 62, 255)); d.ellipse((C - 416, C - 416, C + 416, C + 416), fill=(0, 0, 0, 0))
    y, x = np.mgrid[0:S, 0:S].astype(np.float32); light = np.clip(.95 - .42 * ((x - C) * .55 + (y - C) * .83) / 480, .45, 1.4)[..., None]
    a = np.asarray(im).astype(np.float32); a[..., :3] = np.clip(a[..., :3] * light, 0, 255); return Image.fromarray(a.astype(np.uint8))


def glow(draw, color, soft=16):
    """Light: a sharp core over its own blur."""
    m = Image.new('L', (S, S), 0); draw(ImageDraw.Draw(m)); b = m.resize((S // 4, S // 4)).filter(ImageFilter.GaussianBlur(soft / 4)).resize((S, S))
    a = np.maximum(np.asarray(m, np.float32), np.asarray(b, np.float32) * .9); core = np.asarray(m, np.float32)[..., None] / 255
    rgb = np.array(color, np.float32) * (1 - core * .45) + 255 * core * .45
    return Image.fromarray(np.dstack([rgb, a]).astype(np.uint8))


def waves(x, y, turn, count=3, start=90, step=74, spread=34, width=20):
    def draw(d):
        for i in range(count): r = start + step * i; d.arc((x - r, y - r, x + r, y + r), turn - spread, turn + spread, fill=255 - 45 * i, width=width - 3 * i)
    return draw


def subject(name, size, at, turn=0, cut=True, bright=1.18):
    m = Image.open(f'{sys.argv[1]}/{name}.png').convert('RGBA'); m = m.crop(m.getbbox()); k = size / max(m.size); m = m.resize((round(m.width * k), round(m.height * k)), Image.LANCZOS)
    if turn: m = m.rotate(turn, Image.BICUBIC, expand=True)
    a = np.asarray(m).astype(np.float32); a[..., :3] = np.clip((a[..., :3] / 255) ** .86 * 255 * bright, 0, 255); m = Image.fromarray(a.astype(np.uint8))
    im = Image.new('RGBA', (S, S)); im.paste(m, (round(at[0] - m.width / 2), round(at[1] - m.height / 2)), m)
    edge = im.getchannel('A').filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(2)); dark = Image.new('RGBA', (S, S), (10, 8, 8, 255)); dark.putalpha(edge); out = Image.alpha_composite(dark, im)
    if cut:                                                   # stays inside of the ring below its middle, may stand out of it above
        keep = Image.new('L', (S, S), 0); d = ImageDraw.Draw(keep); d.ellipse((C - 416, C - 416, C + 416, C + 416), fill=255)
        if cut == 'above': d.rectangle((0, 0, S, C * .8), fill=255)
        out.putalpha(Image.fromarray(np.minimum(np.asarray(out.getchannel('A')), np.asarray(keep))))
    return out


def icon(name, deep, light, layers):
    im = Image.alpha_composite(ground(deep, light), rim())
    for l in layers: im = Image.alpha_composite(im, l)
    im.resize((256, 256), Image.LANCZOS).save(f'{sys.argv[2]}/pell/{name}.png')


def clipped(im):
    keep = Image.new('L', (S, S), 0); ImageDraw.Draw(keep).ellipse((C - 416, C - 416, C + 416, C + 416), fill=255); im.putalpha(Image.fromarray(np.minimum(np.asarray(im.getchannel('A')), np.asarray(keep)))); return im


if __name__ == '__main__':
    if len(sys.argv) < 3: raise SystemExit(__doc__)
    GOLD, TEAL, RED, BONE = (255, 176, 74), (84, 226, 216), (255, 96, 60), (255, 222, 164)
    icon('downbeat', (26, 15, 8), (122, 70, 24), [subject('horns', 1130, (640, 640)), clipped(glow(waves(560, 455, 122, 4, 90, 84, 36, 26), GOLD))])
    def beams(d):
        for a in (-26, 0, 26): x, y = C + math.cos(math.radians(a + 90)) * 60, 640 + math.sin(math.radians(a + 90)) * 120; d.line((x, y, x + math.cos(math.radians(a + 90)) * 270, y + math.sin(math.radians(a + 90)) * 270), fill=255, width=22)
    icon('drowned_march', (30, 12, 8), (134, 46, 24), [subject('march', 880, (512, 480), cut='above'), clipped(glow(beams, RED))])
    def rings(d):
        for i in range(3): w, h = 210 + 120 * i, 62 + 38 * i; d.ellipse((C - w, 742 - h, C + w, 742 + h), outline=255 - 50 * i, width=18 - 3 * i)
    icon('low_water', (6, 24, 30), (22, 100, 106), [subject('great_organ', 760, (512, 470), cut='above', bright=1.05), clipped(glow(rings, TEAL))])
    bones = [subject('loose_bone', 520, p, t, False) for p, t in (((330, 420), 28), ((700, 380), -38), ((520, 650), 74))]
    def falls(d):
        for x, y in ((330, 150), (700, 120), (520, 330)): [d.line((x + o, y - 30, x + o, y + 60 - abs(o)), fill=210, width=12) for o in (-46, 0, 46)]
    icon('loose_bones', (24, 18, 12), (104, 80, 50), [clipped(glow(falls, BONE))] + bones)
    def swirl(d):
        for i in range(3): w = 390 - 78 * i; d.arc((C - w, 700 - w * .34, C + w, 700 + w * .34), 20 + 30 * i, 250 + 20 * i, fill=255 - 40 * i, width=20 - 3 * i)
    icon('upbeat', (16, 18, 28), (62, 70, 104), [clipped(glow(swirl, GOLD)), subject('dash', 860, (512, 500), cut='above')])
    def rays(d):
        for i in range(16):
            a = math.radians(i * 22.5 + 11); d.line((C + math.cos(a) * 200, 520 + math.sin(a) * 200, C + math.cos(a) * 470, 520 + math.sin(a) * 470), fill=235, width=16)
    icon('unresolved', (34, 20, 6), (176, 116, 34), [clipped(glow(rays, GOLD, 26)), subject('great_organ', 800, (512, 560), cut='above'), subject('march', 460, (512, 620))])
    p = Image.open(f'{sys.argv[1]}/portrait.png').convert('RGBA'); y = np.linspace(0, 1, 512)[:, None, None]; back = np.broadcast_to((1 - y) * np.array([21, 27, 45]) + y * np.array([5, 6, 10]), (512, 512, 3)).astype(np.uint8)
    Image.alpha_composite(Image.fromarray(back).convert('RGBA'), p).save(f'{sys.argv[2]}/portraits/pell.png')
