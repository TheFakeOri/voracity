"""Makes the pictures of the items, assets/ui/items/<id>.png: a flat shape from tools/item_shapes (from game-icons.net, see assets/CREDITS.md, only moth.svg was drawn for the game)
becomes a piece of metal, bone or glass that is lit from the upper left, on a dark tile in the colour of its group. Needs numpy, scipy, Pillow and
cairosvg. Arguments: ids to make, or none for all. To add an item, put its shape next to the others and list it below."""
import io, os, sys
import cairosvg, numpy as np
from PIL import Image
from scipy import ndimage as nd
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "assets", "ui", "items")
N, S = 512, 128                    # worked at, and saved at
IRON, STEEL, BRASS, BONE, RUST = (150, 156, 164), (186, 194, 202), (196, 158, 96), (214, 200, 172), (176, 104, 74)
HIDE, WAX, BLOOD, ICE, VIOLET, MOSS, INK, EMBER, CLOTH = (166, 124, 86), (222, 206, 168), (178, 62, 54), (156, 194, 208), (156, 134, 186), (134, 152, 108), (128, 140, 168), (222, 142, 78), (146, 150, 142)
WEAPON, BODY, ABILITIES = (74, 40, 30), (42, 54, 40), (42, 43, 60)          # tiles
ITEMS = {
    "whetstone": ("sword-smithing", STEEL, WEAPON), "quick_strap": ("belt-buckles", HIDE, WEAPON), "barbed_edge": ("barbed-nails", IRON, WEAPON), "seventh_toll": ("ringing-bell", BRASS, WEAPON),
    "butchers_hone": ("meat-cleaver", STEEL, WEAPON), "hair_trigger": ("bullets", BRASS, WEAPON), "throwing_hatchet": ("hatchet", IRON, WEAPON), "winners_ledger": ("notebook", WAX, WEAPON),
    "thunder_nail": ("nails", ICE, WEAPON), "war_drum": ("drum", RUST, WEAPON), "late_shadow": ("two-shadows", INK, WEAPON),
    "gallows_edge": ("guillotine", STEEL, WEAPON), "iron_storm": ("circular-sawblade", IRON, WEAPON), "edge_of_ruin": ("bloody-sword", BLOOD, WEAPON),
    "spare_pouch": ("swap-bag", HIDE, WEAPON), "drum_magazine": ("machine-gun-magazine", IRON, WEAPON), "endless_belt": ("heavy-bullets", BRASS, WEAPON),
    "thick_hide": ("animal-hide", HIDE, BODY), "worn_boots": ("walking-boot", HIDE, BODY), "field_dressing": ("bandage-roll", WAX, BODY), "stubborn_root": ("tree-roots", MOSS, BODY),
    "iron_ribs": ("ribcage", BONE, BODY), "warded_cloak": ("cloak", CLOTH, BODY), "runners_greaves": ("greaves", BRASS, BODY), "bitter_kettle": ("cauldron", IRON, BODY),
    "last_flask": ("heart-bottle", BLOOD, BODY), "shackle_breaker": ("breaking-chain", STEEL, BODY), "way_lantern": ("lantern-flame", EMBER, BODY),
    "grave_refusal": ("tombstone", CLOTH, BODY), "colossus_plate": ("breastplate", STEEL, BODY), "turncoat": ("pirate-coat", BRASS, BODY),
    "chipped_focus": ("floating-crystal", VIOLET, ABILITIES), "clockwork_charm": ("clockwork", BRASS, ABILITIES), "long_candle": ("candle-holder", WAX, ABILITIES), "crooked_coin": ("crown-coin", BRASS, ABILITIES),
    "grim_primer": ("evil-book", RUST, ABILITIES), "tide_glass": ("hourglass", ICE, ABILITIES), "frost_phial": ("round-bottom-flask", ICE, ABILITIES), "moth_jar": ("moth", BONE, ABILITIES),
    "endless_wick": ("candle-skull", BONE, ABILITIES), "rift_stone": ("rune-stone", VIOLET, ABILITIES), "trading_mirror": ("mirror-mirror", STEEL, ABILITIES),
    "black_sun": ("spiky-eclipse", EMBER, ABILITIES), "still_hour": ("stopwatch", STEEL, ABILITIES), "red_thread": ("sewing-needle", BLOOD, ABILITIES),
    "duality": ("duality", BONE, WEAPON), "marksman": ("target-shot", BRASS, WEAPON), "magical_arsenal": ("supersonic-bullet", VIOLET, WEAPON), "escalating_resilience": ("shield-echoes", RUST, BODY), "effect_veiler": ("hood", INK, BODY),
    "giant_killer": ("ogre", MOSS, WEAPON), "escalating_exposure": ("beams-aura", VIOLET, ABILITIES),
    "monster_rounds": ("silver-bullet", STEEL, WEAPON), "nest_egg": ("nest-eggs", BRASS, ABILITIES),
    "spilled_ink": ("ink-swirl", INK, ABILITIES), "brass_spyglass": ("spyglass", BRASS, ABILITIES), "drowned_compass": ("compass", ICE, ABILITIES), "widening_echo": ("echo-ripples", STEEL, ABILITIES),
    "boundless_eye": ("third-eye", BONE, ABILITIES), "vast_seal": ("expanded-rays", BRASS, ABILITIES),
    "seeing_double": ("double-face-mask", VIOLET, ABILITIES),
    "ember_seal": ("wax-seal", EMBER, ABILITIES), "moss_seal": ("leaf-swirl", MOSS, BODY), "hollow_seal": ("double-ringed-orb", INK, ABILITIES), "warding_seal": ("shieldcomb", STEEL, BODY),
    "winter_seal": ("snowflake-2", ICE, ABILITIES), "car_battery": ("car-battery", IRON, ABILITIES), "crown_seal": ("crown", BRASS, ABILITIES),
    "fx_moth": ("moth", WAX, ABILITIES),
}

def cloud(seed, size):             # soft noise around 0
    r = np.random.default_rng(seed)
    n = sum(nd.zoom(r.standard_normal((c, c)), N / c, order=1)[:N, :N] * (c / 4) ** -.6 for c in (4, 8, 16, 32, 64) if c <= size)
    return (n - n.mean()) / n.std()

def make(name, shape, color, tile):
    svg = cairosvg.svg2png(url=os.path.join(HERE, "item_shapes", shape + ".svg"), output_width=400, output_height=400)
    mask = np.zeros((N, N)); mask[56:456, 56:456] = np.asarray(Image.open(io.BytesIO(svg)).convert("L")) / 255.
    seed = sum(ord(c) * (i + 1) for i, c in enumerate(name))
    rough, soft = cloud(seed, 64), cloud(seed + 1, 8)
    inside = nd.distance_transform_edt(mask > .5)
    height = nd.gaussian_filter(np.minimum(inside, 15) ** .8 * 1.55 + np.minimum(inside, 60) * .12, 2.2) + rough * .35
    gy, gx = np.gradient(height)
    normal = np.dstack([-gx, -gy, np.full_like(gx, 1.)]); normal /= np.linalg.norm(normal, axis=2, keepdims=True)
    light = np.array([-.5, -.68, .54]); half = light + [0, 0, 1]; half /= np.linalg.norm(half)
    lit = np.clip(normal @ light, 0, 1); shine = np.clip(normal @ half, 0, 1) ** 26
    y, x = np.mgrid[0:N, 0:N] / (N - 1.)
    body = np.array(color) / 255.
    piece = body * (.20 + 1.05 * lit[..., None]) * (1.10 - .36 * y[..., None]) * (1 + .055 * rough[..., None]) + shine[..., None] * (.30 + .3 * body)
    piece *= 1 - .45 * np.exp(-inside / 5.)[..., None]                                 # worn, dark edges
    back = np.array(tile) / 255.
    away = np.hypot(x - .5, y - .46)
    ground = back * (1.28 - 1.35 * away[..., None]) * (1 + .13 * soft[..., None] + .04 * rough[..., None])
    shadow = nd.gaussian_filter(np.roll(mask, (12, 8), (0, 1)), 11)
    ground = ground * (1 - .72 * shadow[..., None])
    out = ground * (1 - mask[..., None]) + piece * mask[..., None]
    box = np.maximum(np.abs(x - .5), np.abs(y - .5)); corner = .07
    q = np.maximum(np.abs(np.dstack([x, y]) - .5) - (.492 - corner), 0); edge = np.hypot(q[..., 0], q[..., 1]) - corner + np.minimum(box - .492 + corner, 0)
    rim = np.clip(1 - np.abs(edge + .014) / .012, 0, 1)
    out = out * (1 - .55 * rim[..., None]) + rim[..., None] * back * (.75 - .5 * y[..., None])
    alpha = np.clip(-edge * N / 2, 0, 1)
    if name.startswith("fx_"): out, alpha = piece, mask                              # flies about in the arena, so it has no tile
    picture = np.dstack([np.clip(out, 0, 1), alpha])
    Image.fromarray((picture * 255 + .5).astype(np.uint8), "RGBA").resize((S, S), Image.LANCZOS).save(os.path.join(OUT, name + ".png"))

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for name, (shape, color, tile) in ITEMS.items():
        if len(sys.argv) < 2 or name in sys.argv[1:]: make(name, shape, color, tile)
