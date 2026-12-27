"""The portraits of the menu, with nothing behind the fighters: python tools/cut_portraits.py TAKEN assets/ui/portraits [ID ...]
TAKEN is the folder that `voracity --portraits TAKEN` wrote to. Without an ID all of them are made. Needs pillow, numpy and scipy."""
import pathlib, sys
import numpy as np
from PIL import Image
from scipy import ndimage

SIZE = 512

def cut(taken, name):
    dark, light, dark_empty, light_empty = (np.asarray(Image.open(taken / f'{name}.{k}.png').convert('RGB')).astype(np.float32) / 255 for k in ('dark', 'light', 'dark_empty', 'light_empty'))
    # Where the background shows through, the two pictures differ by as much as they do without a fighter.
    through = ((light - dark).mean(2) / np.maximum((light_empty - dark_empty).mean(2), .02)).clip(0, 1)
    alpha = np.where((light_empty - dark_empty).mean(2) > .04, 1 - through, np.abs(dark - dark_empty).max(2) > .03)      # high up there may be only sky in both
    alpha = (alpha * 1.04 - .02).clip(0, 1)
    color = ((dark - (1 - alpha)[..., None] * dark_empty) / np.maximum(alpha, .05)[..., None]).clip(0, 1)
    # What can't be seen gets the colour of the nearest edge, or the edges turn dark when the picture is made smaller.
    near = ndimage.distance_transform_edt(alpha < .6, return_distances=False, return_indices=True)
    color = np.where((alpha < .6)[..., None], color[near[0], near[1]], color)
    grey = color @ np.float32([.3, .59, .11])
    color = (grey[..., None] + (color - grey[..., None]) * 1.2).clip(0, 1)     # what is shown small needs more colour, and darker darks
    color = color + .5 * (color - .40) * color * (1 - color)
    picture = Image.fromarray((np.dstack([color, alpha]).clip(0, 1) * 255 + .5).astype(np.uint8), 'RGBA')
    return picture.resize((SIZE, SIZE), Image.LANCZOS)     # taken larger, so that edges get smooth

taken, to = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
for name in sys.argv[3:] or sorted(p.name[:-9] for p in taken.glob('*.dark.png')):
    cut(taken, name).save(to / f'{name}.png')
