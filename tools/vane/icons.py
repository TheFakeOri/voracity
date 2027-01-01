"""Takes the pictures for Vane's icons: icons.py WORK MODELS. Started by make.py."""
import os, sys
src = open(os.path.dirname(os.path.abspath(__file__)) + '/../aldane/icons.py', encoding='utf-8').read(); src = src[src.index('import bpy'):src.index("take('tatters'")]
if 'cpu' in sys.argv: src = src.replace("sc.render.engine = 'BLENDER_EEVEE'", "sc.render.engine = 'CYCLES'; sc.cycles.samples = 24; sc.cycles.use_denoising = True")      # without a graphics card
exec(src)
WANTED = sys.argv[sys.argv.index('--') + 3:]
def picture(name, *a):
    if not [w for w in WANTED if w != 'cpu'] or name in WANTED: take(name, *a)
picture('clapper', 'clapper', (.35, 1, .55), 128, 1.95, (0, -.18, 0))
picture('clapper_up', 'clapper', (1, .05, .25), 90, 1.95, (0, -.18, 0))
picture('link', 'link', (.55, .2, 1), 90, .46, (0, 0, -.06))
picture('bell', 'vane', (.30, -1, .02), 0, 1.02, (0, -.06, 1.80), 'idle', 0)
picture('thrown', 'vane', (.55, -1, .40), 0, 2.5, (0, -.1, .95), 'hurl', .45)
picture('ride', 'vane', (.95, -.55, .25), 0, 2.5, (0, -.1, .85), 'ride', .5)
picture('counter', 'vane', (.35, -1, .30), 0, 2.5, (0, 0, 1.0), 'counter', .4)
picture('knell', 'vane', (.15, -1, -.12), 0, 2.2, (0, 0, 1.45), 'knell', .45)
print('WROTE pictures')
