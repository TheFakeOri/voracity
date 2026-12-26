"""Makes the models and icons of Phase from nothing but these scripts and Halden's skeleton. About two minutes.
  python tools/phase/make.py BLENDER WORK_FOLDER [models] [icons]
BLENDER is the program (5.x), WORK_FOLDER any folder for what is in between. Needs numpy and Pillow, and a graphics card that Cycles can use."""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__)).replace(os.sep, '/') + '/'
REPO = os.path.abspath(HERE + '../..').replace(os.sep, '/') + '/'
if len(sys.argv) < 3: sys.exit(__doc__)
BLENDER, WORK, what = sys.argv[1], os.path.abspath(sys.argv[2]).replace(os.sep, '/') + '/', sys.argv[3:] or ['models', 'icons']


def blender(script, *args, scene=None):
    run = subprocess.run([BLENDER, '-b', *([WORK + scene] if scene else []), '--python-exit-code', '1', '--python', HERE + script, '--', *map(str, args)], cwd=WORK, capture_output=True, text=True, errors='replace')
    if run.returncode: raise SystemExit(f'{script} {args}\n{run.stdout[-3000:]}{run.stderr[-2000:]}')


def together(*jobs):
    with ThreadPoolExecutor(len(jobs)) as pool: list(pool.map(lambda j: j(), jobs))


def python(script): subprocess.run([sys.executable, HERE + script], cwd=WORK, check=True)


os.makedirs(WORK + 'tex', exist_ok=True)
if 'models' in what:
    together(lambda: blender('body.py', REPO + 'assets/models/halden/halden.glb', WORK + 'phase0.blend'), *[lambda n=n: blender('gun.py', n, WORK + n + '.blend') for n in ('fallout', 'switch', 'displacer')])
    together(lambda: blender('bake.py', WORK + 'suit1.blend', "[('suit',['PhaseSuit'],2048)]", '', 1, scene='phase0.blend'),
             lambda: blender('bake.py', WORK + 'armor1.blend', "[('armor',['PhaseArmor'],2048)]", '', 1, scene='phase0.blend'),
             lambda: blender('bake.py', WORK + 'fallout1.blend', "[('fallout',['Body','Drum'],1024)]", '', .45, scene='fallout.blend'),
             lambda: blender('bake.py', WORK + 'switch1.blend', "[('switch',['Body'],1024)]", '', .3, scene='switch.blend'))
    blender('bake.py', WORK + 'displacer1.blend', "[('displacer',['Body'],256)]", '', .3, scene='displacer.blend')
    python('glb.py')
if 'icons' in what:
    models = REPO + 'assets/models/phase/'
    together(lambda: blender('icon_shot.py', models + 'fallout.glb', WORK + 'fallout.png', '(-1,-.30,.25)', -28, .98, '(0,-.14,.075)'),
             lambda: blender('icon_shot.py', models + 'switch.glb', WORK + 'switch.png', '(-1,-.28,.22)', -26, .42, '(0,-.075,.04)'),
             lambda: blender('icon_shot.py', models + 'displacer.glb', WORK + 'displacer.png', '(.5,-1,.55)', 12, .13, '(0,0,0)'),
             lambda: blender('icon_shot.py', models + 'phase.glb', WORK + 'dash.png', '(-1,-.35,.12)', 0, 2.0, '(0,0,.90)', 'Rifle_Run_F', .3, models + 'fallout.glb'))
    python('icon_badge.py')
