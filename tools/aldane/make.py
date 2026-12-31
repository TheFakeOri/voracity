"""Makes the models, icons and portrait of Aldane from nothing but these scripts and Orsin's skeleton. About two minutes.
  python tools/aldane/make.py BLENDER WORK_FOLDER [body] [things] [icons] [cpu]
BLENDER is the program (5.x), WORK_FOLDER any folder for what is in between. Needs numpy and Pillow, and a graphics card that Cycles can use; with cpu the processor paints, for when the card has something else to do."""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__)).replace(os.sep, '/') + '/'
REPO = os.path.abspath(HERE + '../..').replace(os.sep, '/') + '/'
if len(sys.argv) < 3: sys.exit(__doc__)
BLENDER, WORK, what = sys.argv[1], os.path.abspath(sys.argv[2]).replace(os.sep, '/') + '/', [a for a in sys.argv[3:] if a != 'cpu'] or ['body', 'things', 'icons']
DST = REPO + 'assets/models/aldane/'


def blender(script, *args, scene=None):
    if script == 'bake.py' and 'cpu' in sys.argv[3:]: args = (*args, 'cpu')
    run = subprocess.run([BLENDER, '-b', *([WORK + scene] if scene else []), '--python-exit-code', '1', '--python', HERE + script, '--', *map(str, args)], cwd=WORK, stdin=subprocess.DEVNULL, capture_output=True, text=True, errors='replace')
    if run.returncode: raise SystemExit(f'{script} {args}\n{run.stdout[-3000:]}{run.stderr[-2000:]}')
    print('\n'.join(l for l in run.stdout.splitlines() if l.startswith(('JOINED', 'MOVES', 'THING', 'WROTE'))), flush=True)


def together(*jobs):
    with ThreadPoolExecutor(len(jobs)) as pool: list(pool.map(lambda j: j(), jobs))


def body():
    blender('body.py', REPO + 'assets/models/orsin/orsin.glb', WORK + 'body.blend')
    blender('moves.py', WORK + 'moves.blend', scene='body.blend')
    blender('bake.py', DST + 'aldane.glb', WORK, "[('AldaneBody',4096),('AldaneMask',1024),('AldaneEyes',256)]", 1, scene='moves.blend')


def things():
    blender('things.py', WORK)
    together(lambda: blender('bake.py', DST + 'curtain.glb', WORK, "[('Curtain',2048)]", 2.2, scene='curtain.blend'), lambda: blender('bake.py', DST + 'tatter.glb', WORK, "[('Tatter',512)]", 1, scene='tatter.blend'),
             lambda: blender('bake.py', DST + 'mask.glb', WORK, "[('Mask',1024)]", 4, scene='mask.blend'), lambda: blender('bake.py', DST + 'carcosa.glb', WORK, "[('Carcosa',1024)]", 2, scene='carcosa.blend'))


os.makedirs(WORK, exist_ok=True); os.makedirs(DST, exist_ok=True)
together(*[f for n, f in (('body', body), ('things', things)) if n in what] or [lambda: None])
if 'icons' in what: blender('icons.py', WORK, DST); subprocess.run([sys.executable, HERE + 'badges.py', WORK], check=True)
