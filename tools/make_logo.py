#!/usr/bin/env python3
"""Draws the letters of the voracity wordmark, a design of its own: every letter ends in a fang, and the C is an open jaw.
make_logo.py logo.ttf writes them as a font for bake_font; make_logo.py logo.png shows them. Needs numpy, shapely, fonttools and Pillow."""
import sys
import numpy as np
from shapely.geometry import Polygon, Point, box
from shapely.ops import unary_union
from shapely import affinity
H=700.0
def bez(p,n=28):
    p=np.array(p,float); t=np.linspace(0,1,n)[:,None]
    if len(p)==2: return p[0]*(1-t)+p[1]*t
    if len(p)==3: return p[0]*(1-t)**2+2*p[1]*t*(1-t)+p[2]*t*t
    return p[0]*(1-t)**3+3*p[1]*t*(1-t)**2+3*p[2]*t*t*(1-t)+p[3]*t**3
def shape(*curves):
    pts=np.vstack([bez(c) for c in curves]); return Polygon(pts).buffer(0)
def ell(cx,cy,rx,ry,rot=0):
    return affinity.rotate(affinity.scale(Point(cx,cy).buffer(1,quad_segs=64),rx,ry),rot,origin=(cx,cy))
def V():
    # left: a heavy fang, right: a thin blade; the point goes below the line
    left=shape([(0,H),(60,H-14),(96,H-60)],[(96,H-60),(190,300),(318,-70)],[(318,-70),(330,130),(306,250)],[(306,250),(262,440),(214,H-70)],[(214,H-70),(222,H-18),(258,H)],[(258,H),(0,H)])
    right=shape([(312,-62),(402,270),(498,H-50)],[(498,H-50),(494,H-16),(444,H)],[(452,H),(640,H)],[(640,H),(580,H-20),(552,H-70)],[(552,H-70),(460,330),(318,-70)])
    return unary_union([left,right]),640
def A():
    v,_=V(); a=affinity.scale(v,1,-1,origin=(320,H/2))        # an upturned V
    a=affinity.scale(a,-1,1,origin=(320,0))
    # its tongue: a fang that hangs where the crossbar would be
    tooth=shape([(150,232),(300,262),(450,232)],[(450,232),(334,190),(306,34)],[(306,34),(280,190),(150,232)])
    return unary_union([a,tooth]),640
def ring(open_=False):
    o=ell(330,350,330,364); i=ell(352,352,206,318,-7); r=o.difference(i)
    return r
def O():
    r=ring()
    # a bite out of the upper right, two teeth wide
    bite=unary_union([shape([(470,800),(520,640),(496,540)],[(496,540),(590,600),(640,560)],[(640,560),(700,700),(470,800)])])
    return r,660
def arc(cx,cy,rx,ry,a0,a1,n=90):
    a=np.radians(np.linspace(a0,a1,n)); return np.stack([cx+rx*np.cos(a),cy+ry*np.sin(a)],1)
def C():
    # an open jaw: the outer line runs on into two teeth that point at each other
    outer=arc(330,350,330,364,24,336); inner=arc(352,352,210,318,304,58)
    top,bottom=outer[0]+[24,-46],outer[-1]+[24,46]          # the tips
    low=bez([bottom,(575,170),inner[0]]); high=bez([inner[-1],(575,524),top])
    tipl=bez([outer[-1],outer[-1]+[13,21],bottom]); tiph=bez([top,outer[0]+[13,-21],outer[0]])
    return Polygon(np.vstack([outer,tipl,low,inner,high,tiph])).buffer(0),660
def stem(x,w=128,foot=True):
    # a spike: flared head, waist, and a point below the line
    return shape([(x-46,H),(x+8,H-18),(x+10,H-90)],[(x+10,H-90),(x+16,300),(x+w/2-6,-70)],[(x+w/2-6,-70),(x+w-8,300),(x+w-8,H-90)],[(x+w-8,H-90),(x+w-6,H-18),(x+w+46,H)],[(x+w+46,H),(x-46,H)])
def I(): return affinity.translate(stem(46),0,0),220
def R():
    s=stem(46)
    o=shape([(150,H),(520,H+6),(520,H-190)],[(520,H-190),(520,330),(160,312)],[(160,312),(150,H)])
    i=shape([(164,H-44),(372,H-30),(372,H-186)],[(372,H-186),(372,358),(164,352)],[(164,352),(164,H-44)])
    leg=shape([(170,330),(330,336),(372,306)],[(372,306),(470,60),(690,-70)],[(690,-70),(420,-60),(300,170)],[(300,170),(262,290),(170,312)])
    return unary_union([s,o.difference(i),leg]),610
def T():
    bar=shape([(0,H-150),(40,H-20),(100,H)],[(100,H),(540,H)],[(540,H),(600,H-20),(640,H-150)],[(640,H-150),(560,H-66),(440,H-60)],[(440,H-60),(200,H-60)],[(200,H-60),(80,H-66),(0,H-150)])
    s=affinity.translate(stem(0),256,0); s=s.intersection(box(0,-200,700,H-20))
    return unary_union([bar,s]),640
def Y():
    left=shape([(0,H),(60,H-14),(92,H-50)],[(92,H-50),(170,440),(262,290)],[(262,290),(330,280),(372,300)],[(372,300),(270,480),(206,H-60)],[(206,H-60),(214,H-18),(250,H)],[(250,H),(0,H)])
    right=shape([(300,290),(430,480),(494,H-50)],[(494,H-50),(488,H-16),(434,H)],[(434,H),(622,H)],[(622,H),(562,H-20),(532,H-60)],[(532,H-60),(470,460),(372,300)],[(372,300),(330,280),(300,290)])
    s=shape([(252,320),(262,100),(312,-70)],[(312,-70),(372,120),(372,320)],[(372,320),(252,320)])
    return unary_union([left,right,s]),622
glyphs={'V':V,'O':O,'R':R,'A':A,'C':C,'I':I,'T':T,'Y':Y}
# space after a letter, before the next one
gap={'VO':-40,'OR':64,'RA':-70,'AC':-2,'CI':52,'IT':44,'TY':-20}
def build():
    out={}
    for k,f in glyphs.items():
        g,w=f(); out[k]=(g.simplify(.6),w)
    return out
def parts(shape):
    return list(shape.geoms) if hasattr(shape, 'geoms') else [shape]
def write_font(path):
    from fontTools.fontBuilder import FontBuilder
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    from fontTools.ttLib import newTable
    from fontTools.ttLib.tables._k_e_r_n import KernTable_format_0
    from shapely.geometry.polygon import orient
    letters = build()
    order = ['.notdef'] + list(letters)
    outlines, metrics = {'.notdef': TTGlyphPen(None).glyph()}, {'.notdef': (500, 0)}
    for name, (shape, width) in letters.items():
        pen = TTGlyphPen(None)
        for p in parts(shape):
            p = orient(p, -1)
            for loop in [p.exterior, *p.interiors]:
                points = [(round(x), round(y)) for x, y in loop.coords[:-1]]
                pen.moveTo(points[0])
                for q in points[1:]: pen.lineTo(q)
                pen.closePath()
        outlines[name] = pen.glyph()
        metrics[name] = (int(width), int(shape.bounds[0]))
    fb = FontBuilder(1000, isTTF=True)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap({ord(c): c for c in letters})
    fb.setupGlyf(outlines)
    fb.setupHorizontalMetrics(metrics)
    fb.setupHorizontalHeader(ascent=800, descent=-200)
    fb.setupNameTable({'familyName': 'Voracity Wordmark', 'styleName': 'Regular'})
    fb.setupOS2(sTypoAscender=800, sTypoDescender=-200, usWinAscent=800, usWinDescent=200)
    fb.setupPost()
    kern = newTable('kern')
    kern.version = 0
    table = KernTable_format_0()
    table.version, table.coverage, table.kernTable = 0, 1, {(k[0], k[1]): v for k, v in gap.items()}
    kern.kernTables = [table]
    fb.font['kern'] = kern
    fb.save(path)
def draw(path):
    from PIL import Image, ImageDraw
    letters, word, k, x, s = build(), 'VORACITY', .32, 60, 3
    im = Image.new('L', (1700 * s, 420 * s), 0)
    d = ImageDraw.Draw(im)
    for n, ch in enumerate(word):
        shape, width = letters[ch]
        at = lambda c: [((x + a * k) * s, (300 - b * k) * s) for a, b in c]
        for p in parts(shape):
            d.polygon(at(p.exterior.coords), fill=255)
            for h in p.interiors: d.polygon(at(h.coords), fill=0)
        x += (width + gap.get(word[n:n + 2], 0)) * k
    im = im.resize((1700, 420), Image.LANCZOS)
    out = Image.new('RGB', im.size, (14, 15, 18))
    out.paste((236, 229, 215), mask=im)
    out.save(path)
if __name__ == '__main__':
    if len(sys.argv) != 2: sys.exit(__doc__)
    (write_font if sys.argv[1].endswith('.ttf') else draw)(sys.argv[1])
