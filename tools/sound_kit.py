"""Cutting, layering and levelling recordings. Used by make_sounds.py. Needs numpy, scipy and soundfile."""
import os
from functools import lru_cache
from math import gcd
import numpy as np
import soundfile as sf
from scipy.signal import butter, fftconvolve, resample_poly, sosfilt, sosfiltfilt, stft, istft

RATE = 48000
RAW = '.'                                   # folder with the recordings, set by make_sounds.py
_rng = np.random.default_rng(7)             # always the same noise, so the files only change with the recipe


def db(x): return 10 ** (x / 20)
def n(seconds): return int(round(seconds * RATE))


@lru_cache(maxsize=None)
def source(name):
    """A recording as mono 48 kHz. The name may leave out the end."""
    folder, part = os.path.split(name)
    path = os.path.join(RAW, folder)
    hits = sorted(f for f in os.listdir(path) if f.startswith(part) and not f.endswith('.part'))
    if len(hits) != 1: raise SystemExit(f'{name}: {len(hits)} files match in {path}')
    x, rate = sf.read(os.path.join(path, hits[0]), always_2d=True, dtype='float64')
    x = x.mean(1)
    if rate != RATE: g = gcd(rate, RATE); x = resample_poly(x, RATE // g, rate // g)
    return x


def filt(x, kind, freq, order=2): return sosfilt(butter(order, np.array(freq) / (RATE / 2), kind, output='sos'), x)
def hp(x, f, order=2): return filt(x, 'high', f, order)
def lp(x, f, order=2): return filt(x, 'low', f, order)
def bp(x, lo, hi, order=2): return filt(x, 'band', [lo, hi], order)
def bell(x, f, gain, width=1.0):
    """Raises (or with a negative gain lowers) the part around f, width in octaves."""
    return x + (db(gain) - 1) * bp(x, f * 2 ** (-width / 2), min(f * 2 ** (width / 2), RATE * .49), 1)


def envelope(x, ms=5):
    k = max(1, n(ms / 1000))
    return np.sqrt(np.maximum(0, np.convolve(x * x, np.ones(k) / k, 'same')))


def fade(x, start=.002, end=.03):
    x = x.copy()
    a, b = min(len(x), n(start)), min(len(x), n(end))
    if a: x[:a] *= .5 - .5 * np.cos(np.linspace(0, np.pi, a))
    if b: x[-b:] *= .5 + .5 * np.cos(np.linspace(0, np.pi, b))
    return x


def cut(name, at, length, lead=.004, start=.002, end=None):
    """From the first loud moment at or after `at` - .03 s. The attack lands `lead` seconds into the result."""
    x = source(name)
    a = max(0, n(at - .03)); piece = x[a:a + n(length + .1)]
    e = envelope(piece, 1)
    first = int(np.argmax(e > e[:n(min(length, .25) + .03)].max() * db(-22)))
    a = a + first - n(lead)
    y = x[max(0, a):max(0, a) + n(length)]
    if a < 0: y = np.concatenate([np.zeros(-a), y])
    return fade(y - y.mean(), start, end if end is not None else min(.25, length * .45))


def peak_at(name, at, length, when, window=.35, start=None, end=None):
    """For a whoosh: its loudest moment within `window` seconds after `at` lands `when` seconds into the result."""
    x = source(name)
    e = envelope(x[n(at):n(at + window)], 25)
    a = n(at) + int(np.argmax(e)) - n(when)
    y = x[max(0, a):a + n(length)]
    if a < 0: y = np.concatenate([np.zeros(-a), y])
    return fade(y - y.mean(), start if start is not None else when * .7, end if end is not None else (length - when) * .7)


def part(name, at, length, start=.01, end=.05): return fade(source(name)[n(at):n(at + length)], start, end)


def pitch(x, by):
    """Higher and shorter above 1, lower and longer below."""
    t = np.arange(0, len(x) - 1, by); i = t.astype(int); f = t - i
    p = np.pad(x, (1, 2))
    a, b, c, d = p[i], p[i + 1], p[i + 2], p[i + 3]
    if by > 1: a, b, c, d = (lambda q: (q[i], q[i + 1], q[i + 2], q[i + 3]))(np.pad(sosfiltfilt(butter(4, .92 / by, 'low', output='sos'), x), (1, 2)))
    return b + .5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)))


def quiet(x, amount=12, floor=10):
    """Lowers steady background noise: whatever stays near the level of the quietest `floor` percent of the time."""
    if len(x) < 4096: return x
    _, _, s = stft(x, RATE, nperseg=1024, noverlap=768)
    m = np.abs(s); bed = np.percentile(m, floor, axis=1, keepdims=True) * 2.2
    gain = np.clip((m - bed) / (m + 1e-12), db(-amount), 1)
    gain = (gain + np.pad(gain, ((0, 0), (1, 0)))[:, :-1] + np.pad(gain, ((0, 0), (0, 1)))[:, 1:]) / 3
    _, y = istft(s * gain, RATE, nperseg=1024, noverlap=768)
    return np.pad(y, (0, max(0, len(x) - len(y))))[:len(x)]


def sizzle(x, gain=-10, lo=5000, hi=15000, follow=1800, ms=4):
    """Old film recordings end near 6 to 8 kHz. Noisy sounds (whooshes, blasts, gravel, fire) get their missing top back:
    fresh noise up there that moves exactly like the treble the recording does have."""
    e = envelope(hp(x, follow), ms)
    y = bp(_rng.standard_normal(len(x)), lo, hi, 2)
    return x + db(gain) * e * y / (np.std(y) + 1e-12)


def air(x, gain=-12, from_=2500, above=6500):
    """The same for sounds with a tone (metal, voices, glass): overtones made from their own treble."""
    h = hp(x, from_); r = envelope(h, 20).max() + 1e-9
    y = lp(hp(np.tanh(4 * h / r) + .35 * np.abs(np.tanh(4 * h / r)), above, 4), 16000)
    return x + db(gain) * y * r


def drive(x, amount=2.0):
    p = np.abs(x).max() + 1e-12
    return np.tanh(x / p * amount) / np.tanh(amount) * p


def squash(x, amount=.45, ms=9, most=20):
    """Lifts what comes after a hard attack, so that a shot is a blow and not only a tick."""
    e = envelope(x, ms); e = np.maximum(e / e.max(), db(-46))
    return x * np.minimum(e ** -amount, db(most)) * db(-most * .3)


def shape(x, hold, fall):
    """Stays for `hold` seconds, then falls by 60 dB in `fall` seconds."""
    t = np.maximum(0, np.arange(len(x)) / RATE - hold)
    return x * 10 ** (-3 * t / fall)


def bite(x, gain=6, ms=.012):
    """Sharpens the attack of a recording that starts at once: louder at first, back to normal within a few hundredths of a second."""
    a = int(np.argmax(np.abs(x) > np.abs(x).max() * .25))
    t = np.maximum(0, np.arange(len(x)) - a) / RATE
    return x * (1 + (db(gain) - 1) * np.exp(-t / ms))


def strike(x, ahead=1, within=.04, ms=.05):
    """Old film blasts swell up slowly. A blow in a game has to be loudest when it lands: the first moment is lifted `ahead` dB over all that follows."""
    e = envelope(weigh(x.mean(1) if x.ndim > 1 else x), 10); t = np.arange(len(x)) / RATE
    for _ in range(6):
        missing = ahead + 20 * np.log10(e[n(within):].max() / e[:n(within)].max())
        if missing <= .1: break
        g = 1 + (db(missing) - 1) * np.exp(-np.maximum(0, t - .02) / ms)
        x = x * (g[:, None] if x.ndim > 1 else g); e = e * g
    return x


def level(x, to=-16):
    """Loudest 60 ms at this many dB, weighted the way ears weigh it."""
    w = weigh(x)
    return x * db(to) / (envelope(w, 60).max() + 1e-12)


def weigh(x):                               # close to ITU-R BS.1770 for one channel
    return hp(x, 38) + (db(4) - 1) * hp(x, 1500, 1)


def mix(*layers):
    """Layers are arrays or (array, dB) or (array, dB, delay in seconds)."""
    parts = [(l, 0, 0) if isinstance(l, np.ndarray) else (l + (0, 0))[:3] for l in layers]
    out = np.zeros(max(len(x) + n(t) for x, _, t in parts))
    for x, g, t in parts: out[n(t):n(t) + len(x)] += x * db(g)
    return out


def _tail(seconds, dark, seed):
    r = np.random.default_rng(seed); t = np.arange(n(seconds)) / RATE
    y = np.zeros(len(t))
    for lo, hi, last in ((150, 700, 1.0), (700, 2500, .75), (2500, 8000, .4)):
        y += bp(r.standard_normal(len(t)), lo, hi) * 10 ** (-3 * t / (seconds * last)) * (dark if lo == 2500 else 1)
    y *= np.clip((t - .018) / .05, 0, 1)
    for d, g in ((.013, .5), (.021, -.42), (.034, .33), (.047, -.27), (.066, .22), (.089, -.16)):   # the nearest walls
        i = n(d * r.uniform(.93, 1.07)); y[i:i + 40] += g * 9 * np.hanning(40)[:len(y) - i]
    return y / np.sqrt((y * y).sum())


def yard(x, wet=-20, seconds=.7, dark=.5, stereo=False):
    """The echo of the ruined courtyard, so that recordings from many rooms end up in the same place."""
    x2 = np.concatenate([x, np.zeros(n(seconds * .9))])
    sides = [fftconvolve(x, _tail(seconds, dark, 11 + s))[:len(x2)] for s in range(2 if stereo else 1)]
    sides = [x2 + db(wet) * np.pad(s, (0, len(x2) - len(s))) * 1.0 for s in sides]
    return np.stack(sides, 1) if stereo else sides[0]


def trim(x, below=-54):
    """Cuts the silent end."""
    m = np.abs(x).max(1) if x.ndim > 1 else np.abs(x)
    loud = np.nonzero(envelope(m, 10) > m.max() * db(below))[0]
    end = min(len(x), (loud[-1] if len(loud) else 0) + n(.03))
    y = x[:end].copy(); k = min(len(y), n(.03)); ramp = np.linspace(1, 0, k) ** 2
    y[-k:] *= ramp[:, None] if x.ndim > 1 else ramp
    return y


def loop(x, cross):
    """Ends the way it starts."""
    k = n(cross); t = np.linspace(0, 1, k); up, down = np.sin(t * np.pi / 2), np.cos(t * np.pi / 2)
    if x.ndim > 1: up, down = up[:, None], down[:, None]
    return np.concatenate([x[-k:] * down + x[:k] * up, x[k:-k]])


def finish(x, to=-16, ceiling=-1.5, looped=False):
    """The final level. Peaks above the ceiling are pressed down softly, not cut off."""
    m = x.mean(1) if x.ndim > 1 else x
    e = envelope(weigh(m), 60)
    x = x * db(to) / ((np.sqrt((e * e).mean()) if looped else e.max()) + 1e-12)
    c = db(ceiling); knee = c * .6; a = np.abs(x)
    over = a > knee
    x[over] = np.sign(x[over]) * (knee + (c - knee) * np.tanh((a[over] - knee) / (c - knee)))
    return x


def save(path, x):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with sf.SoundFile(path, 'w', RATE, 1 if x.ndim == 1 else x.shape[1], format='OGG', subtype='VORBIS', compression_level=.4) as f:
        for i in range(0, len(x), 24000): f.write(x[i:i + 24000])     # libsndfile overruns its stack with long blocks
