"""
Vectra placeholder sound generator.

Every sound is synthesized from scratch here (noise, oscillators, filters, envelopes, modal resonators).
No recordings or samples from anywhere are used, so the output is original and free of third-party
licenses. Released under CC0 1.0 (see Audio/Placeholder/LICENSE.md).

Run (outside Unreal, needs Python 3 + numpy):
    python Tools/Audio/vectra_make_placeholder_sounds.py            # writes Audio/Placeholder/<Group>/SW_<Cue>_NN.wav
    python Tools/Audio/vectra_make_placeholder_sounds.py --only Gun # only cues starting with "Gun"

Then in the Unreal Editor run Tools/Audio/vectra_import_sounds.py once to turn the WAVs into sound assets
under /Game/Vectra/Audio (the game finds them there by name; see Docs/AUDIO.md).

Naming: SW_<Cue>_01.wav, _02 ... are variations picked at random; SW_<Cue>_Far_01.wav is the distant layer
for gunshots and explosions; cues ending in _Loop are seamless loops.
"""

import argparse
import math
import os
import wave

import numpy as np

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
OUT = os.path.join(ROOT, "Audio", "Placeholder")

SR_HI = 44100   # gunshots, explosions, impacts
SR_LO = 32000   # everything else (UE resamples; keeps the repo smaller)
SR_FAR = 22050  # distant layers (already low-passed below ~1.5 kHz)

# =====================================================================================
#  DSP toolkit
# =====================================================================================

class Gen:
    def __init__(self, seed, sr):
        self.rng = np.random.default_rng(seed)
        self.sr = sr

    def t(self, dur):
        return np.arange(int(dur * self.sr)) / self.sr

    def n(self, dur):
        return int(dur * self.sr)

    def noise(self, dur):
        return self.rng.standard_normal(self.n(dur))

    def r(self, a, b):
        return float(self.rng.uniform(a, b))


def _spectrum_filter(x, sr, fn):
    """causal (minimum-phase) filter with magnitude response fn(freqs). Minimum phase keeps transients sharp:
    a zero-phase filter would smear every click and gunshot backwards in time (pre-ringing)"""
    if len(x) == 0:
        return x
    n = 1 << int(math.ceil(math.log2(len(x) * 2)))
    f = np.fft.rfftfreq(n, 1.0 / sr)
    mag = np.maximum(np.asarray(fn(f), dtype=float) * np.ones_like(f), 1e-7)
    # real cepstrum of the magnitude, folded onto positive time = minimum-phase spectrum
    c = np.fft.irfft(np.log(mag), n)
    fold = np.zeros(n)
    fold[0] = c[0]
    fold[1 : n // 2] = 2 * c[1 : n // 2]
    fold[n // 2] = c[n // 2]
    H = np.exp(np.fft.rfft(fold, n))
    X = np.fft.rfft(x, n)
    return np.fft.irfft(X * H, n)[: len(x)]


def lp(x, sr, fc, order=2):
    return _spectrum_filter(x, sr, lambda f: 1.0 / np.sqrt(1.0 + (f / max(fc, 1.0)) ** (2 * order)))


def hp(x, sr, fc, order=2):
    return _spectrum_filter(x, sr, lambda f: 1.0 / np.sqrt(1.0 + (max(fc, 1.0) / np.maximum(f, 1e-3)) ** (2 * order)))


def bp(x, sr, lo, hi, order=2):
    return lp(hp(x, sr, lo, order), sr, hi, order)


def peak(x, sr, fc, q=4.0, gain=1.0):
    """resonant bump at fc"""
    bw = fc / q
    return x + gain * _spectrum_filter(x, sr, lambda f: np.exp(-0.5 * ((f - fc) / bw) ** 2))


def env_exp(n, sr, tau, attack=0.0):
    t = np.arange(n) / sr
    e = np.exp(-t / max(tau, 1e-4))
    if attack > 0:
        e *= np.clip(t / attack, 0, 1)
    return e


def env_ad(n, sr, attack, decay):
    t = np.arange(n) / sr
    a = np.clip(t / max(attack, 1e-4), 0, 1)
    d = np.exp(-np.maximum(t - attack, 0) / max(decay, 1e-4))
    return a * d


def pad(x, n):
    if len(x) >= n:
        return x[:n]
    return np.concatenate([x, np.zeros(n - len(x))])


def mix(total, *parts):
    """parts: (signal, start_seconds, sr)"""
    out = np.zeros(total)
    for sig, start, sr in parts:
        i = int(start * sr)
        if i >= total:
            continue
        seg = sig[: total - i]
        out[i : i + len(seg)] += seg
    return out


def sine(g, dur, f0, f1=None, phase=0.0):
    t = g.t(dur)
    if f1 is None:
        return np.sin(2 * np.pi * f0 * t + phase)
    # exponential sweep
    k = math.log(max(f1, 1) / max(f0, 1)) / max(dur, 1e-4)
    if abs(k) < 1e-6:
        return np.sin(2 * np.pi * f0 * t + phase)
    ph = 2 * np.pi * f0 * (np.exp(k * t) - 1) / k
    return np.sin(ph + phase)


def saw(g, dur, f0, f1=None):
    t = g.t(dur)
    f = np.full_like(t, f0) if f1 is None else f0 * (f1 / f0) ** (t / max(dur, 1e-4))
    ph = np.cumsum(f) / g.sr
    return 2 * (ph - np.floor(ph + 0.5))


def square(g, dur, f0, f1=None):
    return np.sign(saw(g, dur, f0, f1) + 1e-9)


def modal(g, dur, freqs, decays, amps=None, strike=0.002):
    """struck object: sum of decaying sines (wood knocks, metal clanks)"""
    t = g.t(dur)
    out = np.zeros_like(t)
    amps = amps or [1.0] * len(freqs)
    for f, d, a in zip(freqs, decays, amps):
        out += a * np.sin(2 * np.pi * f * t + g.r(0, 6.28)) * np.exp(-t / d)
    out *= np.clip(t / strike, 0, 1)
    return out


def click(g, dur=0.004, hpf=2000, sr=None):
    sr = sr or g.sr
    x = g.noise(dur) * env_exp(g.n(dur), g.sr, dur / 3)
    return hp(x, g.sr, hpf)


def grains(g, dur, rate, glen, lo, hi, amp_jitter=0.6):
    """random tiny clicks: gravel, snow crunch, crackles, debris"""
    n = g.n(dur)
    out = np.zeros(n)
    count = int(rate * dur)
    gl = max(8, int(glen * g.sr))
    for _ in range(count):
        i = int(g.r(0, max(1, n - gl)))
        a = 1.0 - g.r(0, amp_jitter)
        grain = g.rng.standard_normal(gl) * np.exp(-np.arange(gl) / (gl / 4))
        out[i : i + gl] += a * grain
    return bp(out, g.sr, lo, hi)


def reverb(g, x, tail, wet=0.3, lpf=4000):
    """outdoor-ish tail: convolve with decaying filtered noise"""
    ir_n = g.n(tail)
    ir = g.noise(tail) * env_exp(ir_n, g.sr, tail / 5)
    ir = lp(ir, g.sr, lpf)
    ir /= np.sqrt(np.sum(ir ** 2)) + 1e-9
    n = len(x) + ir_n
    N = 1 << int(math.ceil(math.log2(n)))
    y = np.fft.irfft(np.fft.rfft(x, N) * np.fft.rfft(ir, N), N)[:n]
    return pad(x, n) + wet * y


def echo(g, x, delays, gains, lpf=2500):
    n = len(x) + g.n(max(delays) + 0.01)
    out = pad(x, n)
    for d, a in zip(delays, gains):
        e = lp(x, g.sr, lpf) * a
        i = g.n(d)
        out[i : i + len(e)] += e[: n - i]
    return out


def formant_voice(g, dur, f0, f1, formants, breath=0.15):
    """a short "uh" / "ahh" grunt: pulse train through formant bumps"""
    t = g.t(dur)
    f = f0 * (f1 / f0) ** (t / dur)
    ph = np.cumsum(f) / g.sr
    pulses = (ph - np.floor(ph)) < 0.08
    src = pulses.astype(float) - 0.08 + breath * g.noise(dur) * 0.3
    src = lp(src, g.sr, 3500)
    out = np.zeros_like(src)
    for fc, bw, a in formants:
        out += a * _spectrum_filter(src, g.sr, lambda fr, fc=fc, bw=bw: np.exp(-0.5 * ((fr - fc) / bw) ** 2))
    return out


def make_loop(x, sr, xfade=0.25):
    """seamless loop: crossfade the tail into the head"""
    n = int(xfade * sr)
    if len(x) <= 2 * n:
        return x
    head, body, tail = x[:n], x[n:-n], x[-n:]
    w = np.linspace(0, 1, n)
    joined = tail * (1 - w) + head * w
    return np.concatenate([joined, body])


def finish(x, level=0.9, fade=0.01, sr=SR_LO, loop=False):
    x = np.nan_to_num(x)
    x = x - np.mean(x)
    if not loop:
        n = int(fade * sr)
        if n > 0 and len(x) > n:
            x[-n:] *= np.linspace(1, 0, n)
    m = np.max(np.abs(x)) + 1e-9
    return x / m * min(level, 0.97)


class Sig(np.ndarray):
    """ndarray whose + and - pad the shorter signal with silence and whose * trims to the shorter one,
    so layers of slightly different lengths can be summed without bookkeeping"""

    def __array_finalize__(self, obj):
        pass

    @staticmethod
    def _pair(a, b, grow):
        if np.ndim(a) == 1 and np.ndim(b) == 1 and len(a) != len(b):
            a = np.asarray(a); b = np.asarray(b)
            if grow:
                n = max(len(a), len(b))
                a = pad(a, n); b = pad(b, n)
            else:
                n = min(len(a), len(b))
                a = a[:n]; b = b[:n]
        return np.asarray(a), np.asarray(b)

    def __add__(self, o):  a, b = Sig._pair(self, o, True);  return (a + b).view(Sig)
    def __radd__(self, o): a, b = Sig._pair(o, self, True);  return (a + b).view(Sig)
    def __sub__(self, o):  a, b = Sig._pair(self, o, True);  return (a - b).view(Sig)
    def __rsub__(self, o): a, b = Sig._pair(o, self, True);  return (a - b).view(Sig)
    def __mul__(self, o):  a, b = Sig._pair(self, o, False); return (a * b).view(Sig)
    def __rmul__(self, o): a, b = Sig._pair(o, self, False); return (a * b).view(Sig)
    def __iadd__(self, o): return self.__add__(o)
    def __imul__(self, o): return self.__mul__(o)


def _sigwrap(fn):
    def w(*a, **k):
        r = fn(*a, **k)
        return r.view(Sig) if isinstance(r, np.ndarray) and r.ndim == 1 else r
    w.__name__ = fn.__name__
    return w


for _name in ["_spectrum_filter", "lp", "hp", "bp", "peak", "env_exp", "env_ad", "pad", "mix", "sine", "saw", "square",
              "modal", "click", "grains", "reverb", "echo", "formant_voice", "make_loop", "finish"]:
    globals()[_name] = _sigwrap(globals()[_name])
Gen.noise = _sigwrap(Gen.noise)
Gen.t = _sigwrap(Gen.t)


# =====================================================================================
#  Sound recipes
# =====================================================================================

# ---------- guns ----------
# family: ballistic, electric, pneumatic, rail, launcher, harpoon, slag, air
GUNS = {
    #  id                family        size  bright  extra
    "Default":         ("ballistic",   0.5,  0.6,   None),
    "apex_47":         ("ballistic",   0.75, 0.55,  None),
    "valkyrie_m":      ("ballistic",   0.6,  0.7,   None),
    "cinder_7":        ("ballistic",   0.6,  0.65,  "sizzle"),
    "scrapper_556":    ("ballistic",   0.65, 0.45,  "rattle"),
    "rivet_9":         ("pneumatic",   0.35, 0.8,   None),
    "jolt_x":          ("electric",    0.35, 0.8,   None),
    "skitter":         ("ballistic",   0.3,  0.8,   None),
    "buzzsaw_45":      ("ballistic",   0.4,  0.6,   None),
    "slag_hammer":     ("slag",        1.0,  0.35,  None),
    "breacher_12":     ("ballistic",   0.9,  0.4,   "pump"),
    "shrapnel_8":      ("ballistic",   0.8,  0.45,  None),
    "kinetic_0":       ("air",         0.9,  0.4,   None),
    "vulture_308":     ("ballistic",   0.85, 0.6,   None),
    "long_line":       ("ballistic",   0.8,  0.75,  None),
    "rail_spike":      ("rail",        1.0,  0.8,   None),
    "deadeye_mk2":     ("ballistic",   0.8,  0.55,  "lever"),
    "overclock_lmg":   ("ballistic",   0.8,  0.5,   None),
    "thumper_gl":      ("launcher",    0.7,  0.3,   None),
    "arc_welder":      ("electric",    0.5,  0.6,   "beam"),
    "harpoon_x":       ("harpoon",     0.7,  0.5,   None),
    "proto_rail_spike":("rail",        1.0,  0.95,  None),
    "vented_overclock":("ballistic",   0.85, 0.55,  None),
    "hyper_arc_welder":("electric",    0.6,  0.75,  "beam"),
    "apex_launcher":   ("launcher",    1.0,  0.35,  "rocket"),
}

RELOAD_FAMILY = {
    "breacher_12": "shells", "shrapnel_8": "drum", "slag_hammer": "break", "kinetic_0": "shells",
    "deadeye_mk2": "lever", "rail_spike": "rail", "proto_rail_spike": "rail", "jolt_x": "cell",
    "arc_welder": "cell", "hyper_arc_welder": "cell", "overclock_lmg": "belt", "vented_overclock": "belt",
    "thumper_gl": "launcher", "harpoon_x": "harpoon", "rivet_9": "nails", "scrapper_556": "drum",
}


def gun_fire(g, gun, far=False, suppressed=False):
    fam, size, bright, extra = GUNS[gun]
    sr = g.sr
    dur = 1.6 + size * 1.2 if not far else 3.0 + size * 1.5
    total = g.n(dur)
    parts = []

    if suppressed:
        thump = sine(g, 0.12, 180, 60) * env_exp(g.n(0.12), sr, 0.03)
        puff = bp(g.noise(0.15), sr, 400, 3000) * env_exp(g.n(0.15), sr, 0.025)
        mech = modal(g, 0.12, [2400, 3700, 5100], [0.02, 0.015, 0.01]) * 0.5
        x = mix(g.n(0.5), (thump, 0, sr), (puff * 0.8, 0, sr), (mech, 0.004, sr))
        return finish(reverb(g, x, 0.35, 0.12, 2500), 0.85, sr=sr)

    if fam in ("ballistic", "slag"):
        crack = click(g, 0.003 + 0.002 * size, 1500)
        body_tau = 0.015 + 0.05 * size
        body = bp(g.noise(0.4), sr, 250 + 300 * (1 - size), 2500 + 6000 * bright) * env_exp(g.n(0.4), sr, body_tau)
        thump = sine(g, 0.35, 140 - 60 * size, 45) * env_exp(g.n(0.35), sr, 0.04 + 0.08 * size)
        mech = modal(g, 0.08, [1800 * (1.4 - size * 0.4), 2900, 4300], [0.012, 0.01, 0.008]) * 0.25
        parts += [(crack * 1.5, 0, sr), (body, 0, sr), (thump * (0.8 + size), 0, sr), (mech, 0.003, sr)]
        if fam == "slag":
            sizzle = hp(g.noise(0.6), sr, 3000) * env_exp(g.n(0.6), sr, 0.2) * 0.25
            parts.append((sizzle, 0.02, sr))
        if extra == "sizzle":
            parts.append((hp(g.noise(0.3), sr, 4000) * env_exp(g.n(0.3), sr, 0.08) * 0.25, 0.01, sr))
        if extra == "rattle":
            parts.append((grains(g, 0.08, 400, 0.002, 1500, 6000) * 0.4, 0.01, sr))
    elif fam == "electric":
        zdur = 0.12 if extra == "beam" else 0.16
        zap = saw(g, zdur, 900 + 600 * bright, 220) * env_exp(g.n(zdur), sr, 0.04)
        buzz = square(g, zdur, 120) * 0.3 * env_exp(g.n(zdur), sr, 0.05)
        crackle = grains(g, zdur, 900, 0.0015, 2000, 9000) * 0.6
        snap = click(g, 0.003, 2500)
        parts += [(lp(zap, sr, 7000), 0, sr), (buzz, 0, sr), (crackle, 0, sr), (snap, 0, sr)]
        dur = 0.9 if not far else 2.0
        total = g.n(dur)
    elif fam == "pneumatic":
        hiss = bp(g.noise(0.12), sr, 1500, 9000) * env_ad(g.n(0.12), sr, 0.003, 0.03)
        clack = modal(g, 0.06, [2200, 3400, 5200], [0.01, 0.008, 0.006])
        thunk = sine(g, 0.08, 260, 120) * env_exp(g.n(0.08), sr, 0.02)
        parts += [(hiss, 0, sr), (clack * 0.8, 0.002, sr), (thunk * 0.6, 0, sr)]
        dur = 0.8 if not far else 1.8
        total = g.n(dur)
    elif fam == "air":
        whomp = lp(g.noise(0.5), sr, 900) * env_ad(g.n(0.5), sr, 0.004, 0.09)
        thump = sine(g, 0.4, 110, 40) * env_exp(g.n(0.4), sr, 0.1)
        hiss = hp(g.noise(0.6), sr, 2500) * env_ad(g.n(0.6), sr, 0.01, 0.15) * 0.4
        crack = click(g, 0.004, 1200)
        parts += [(whomp, 0, sr), (thump * 1.4, 0, sr), (hiss, 0.01, sr), (crack, 0, sr)]
    elif fam == "rail":
        crack = click(g, 0.004, 1200) * 2
        pew = sine(g, 0.25, 5200 * bright + 1500, 180) * env_exp(g.n(0.25), sr, 0.06)
        boom = sine(g, 0.6, 90, 35) * env_exp(g.n(0.6), sr, 0.15)
        body = bp(g.noise(0.5), sr, 300, 7000) * env_exp(g.n(0.5), sr, 0.06)
        zing = hp(saw(g, 0.4, 3000, 8000), sr, 2000) * env_exp(g.n(0.4), sr, 0.08) * 0.2
        parts += [(crack, 0, sr), (pew * 0.7, 0, sr), (boom * 1.5, 0, sr), (body, 0, sr), (zing, 0.01, sr)]
    elif fam == "launcher":
        thoonk = sine(g, 0.3, 160, 55) * env_exp(g.n(0.3), sr, 0.07)
        tube = peak(lp(g.noise(0.25), sr, 1200) * env_exp(g.n(0.25), sr, 0.04), sr, 420, 6, 3)
        parts += [(thoonk * 1.2, 0, sr), (tube, 0, sr)]
        if extra == "rocket":
            roar = lp(g.noise(1.2), sr, 3000) * env_ad(g.n(1.2), sr, 0.02, 0.35)
            parts += [(roar, 0.02, sr), (click(g, 0.005, 800) * 1.5, 0, sr)]
    elif fam == "harpoon":
        twang = modal(g, 0.7, [110, 221, 334, 452], [0.25, 0.2, 0.12, 0.08], [1, 0.6, 0.4, 0.2])
        thwack = lp(g.noise(0.1), sr, 2500) * env_exp(g.n(0.1), sr, 0.015)
        whoosh = bp(g.noise(0.4), sr, 600, 3000) * env_ad(g.n(0.4), sr, 0.05, 0.12) * 0.5
        parts += [(twang, 0, sr), (thwack * 1.3, 0, sr), (whoosh, 0.01, sr)]

    x = mix(total, *parts)

    if extra == "pump" and not far:
        pump = mix(g.n(0.3), (modal(g, 0.08, [900, 1700, 2600], [0.02, 0.015, 0.01]) + lp(g.noise(0.08), sr, 2000) * 0.3, 0, sr),
                   (modal(g, 0.08, [700, 1500, 2300], [0.03, 0.02, 0.015]) + lp(g.noise(0.08), sr, 2000) * 0.3, 0.17, sr))
        x = mix(total, (x, 0, sr), (pump * 0.35, 0.45, sr))
    if extra == "lever" and not far:
        lever = mix(g.n(0.3), (modal(g, 0.07, [1300, 2400], [0.02, 0.015]), 0, sr), (modal(g, 0.09, [1000, 2100], [0.025, 0.02]), 0.14, sr))
        x = mix(total, (x, 0, sr), (lever * 0.3, 0.32, sr))

    if far:
        # distant: no crack, highs gone, rolling echoes off terrain
        x = lp(x, sr, 900 + 600 * bright, 3)
        x = echo(g, x, [g.r(0.25, 0.4), g.r(0.6, 0.9), g.r(1.1, 1.5)], [0.5, 0.35, 0.2], 600)
        x = reverb(g, x, 2.2, 0.6, 700)
        return finish(x, 0.8, 0.2, sr=sr)

    x = echo(g, x, [g.r(0.09, 0.16), g.r(0.22, 0.35)], [0.25, 0.12], 2500)
    x = reverb(g, x, 0.6 + size * 0.6, 0.25, 4000)
    return finish(x, 0.98, 0.1, sr=sr)


def gun_reload(g, gun, end):
    fam = RELOAD_FAMILY.get(gun, "mag")
    sr = g.sr
    clk = lambda f, d=0.05: modal(g, d, [f, f * 1.63, f * 2.7], [d / 3, d / 4, d / 5]) + lp(g.noise(d), sr, 3000) * env_exp(g.n(d), sr, d / 6) * 0.4
    slide = lambda d: bp(g.noise(d), sr, 800, 4000) * env_ad(g.n(d), sr, d * 0.3, d * 0.3) * 0.4
    if fam == "mag":
        x = mix(g.n(0.6), (clk(1800), 0, sr), (slide(0.25), 0.05, sr)) if not end else \
            mix(g.n(0.8), (clk(900, 0.08) * 1.2, 0, sr), (clk(2200), 0.06, sr), (clk(1500), 0.3, sr), (clk(1200, 0.07), 0.42, sr))
    elif fam == "drum":
        x = mix(g.n(0.7), (clk(1200), 0, sr), (slide(0.35), 0.06, sr), (grains(g, 0.2, 200, 0.003, 800, 5000) * 0.3, 0.2, sr)) if not end else \
            mix(g.n(0.9), (clk(700, 0.1) * 1.3, 0, sr), (grains(g, 0.15, 250, 0.003, 800, 5000) * 0.3, 0.05, sr), (clk(1500), 0.4, sr), (clk(1200), 0.55, sr))
    elif fam == "shells":
        x = mix(g.n(0.5), (clk(1600), 0, sr), (clk(1300), 0.25, sr)) if not end else \
            mix(g.n(0.7), (clk(900, 0.08), 0, sr), (lp(g.noise(0.1), sr, 2000) * 0.4, 0.02, sr), (clk(700, 0.1), 0.2, sr))
    elif fam == "break":
        x = mix(g.n(0.6), (clk(600, 0.12) * 1.2, 0, sr), (modal(g, 0.3, [180, 410], [0.08, 0.05]) * 0.3, 0.02, sr)) if not end else \
            mix(g.n(0.6), (clk(500, 0.12) * 1.5, 0, sr), (clk(1800), 0.08, sr))
    elif fam == "lever":
        x = mix(g.n(0.5), (clk(1500), 0, sr), (clk(1200), 0.2, sr)) if not end else \
            mix(g.n(0.6), (clk(1300), 0, sr), (clk(1000, 0.07), 0.15, sr))
    elif fam == "rail":
        x = mix(g.n(0.6), (clk(1000, 0.08), 0, sr), (hp(g.noise(0.3), sr, 3000) * env_exp(g.n(0.3), sr, 0.08) * 0.3, 0.02, sr)) if not end else \
            mix(g.n(1.0), (clk(800, 0.08), 0, sr), (sine(g, 0.7, 300, 3200) * env_ad(g.n(0.7), sr, 0.6, 0.05) * 0.35, 0.08, sr))
    elif fam == "cell":
        x = mix(g.n(0.5), (clk(2000), 0, sr), (hp(g.noise(0.15), sr, 2500) * env_exp(g.n(0.15), sr, 0.04) * 0.4, 0.01, sr)) if not end else \
            mix(g.n(0.8), (clk(1100, 0.07), 0, sr), (sine(g, 0.45, 400, 1800) * env_ad(g.n(0.45), sr, 0.35, 0.08) * 0.3, 0.05, sr))
    elif fam == "belt":
        x = mix(g.n(0.8), (clk(900, 0.1), 0, sr), (grains(g, 0.4, 160, 0.004, 500, 4000) * 0.4, 0.1, sr)) if not end else \
            mix(g.n(1.0), (grains(g, 0.35, 180, 0.004, 500, 4000) * 0.4, 0, sr), (clk(600, 0.14) * 1.4, 0.4, sr), (clk(1500), 0.6, sr))
    elif fam == "launcher":
        x = mix(g.n(0.6), (clk(700, 0.1), 0, sr), (grains(g, 0.25, 60, 0.006, 300, 3000) * 0.4, 0.1, sr)) if not end else \
            mix(g.n(0.7), (clk(500, 0.14) * 1.3, 0, sr), (clk(900, 0.08), 0.2, sr))
    elif fam == "harpoon":
        x = mix(g.n(0.6), (clk(1200), 0, sr), (slide(0.3), 0.05, sr)) if not end else \
            mix(g.n(1.0), *[(clk(1700 + 60 * i, 0.03) * 0.6, 0.05 * i, sr) for i in range(10)], (clk(800, 0.1), 0.55, sr))
    elif fam == "nails":
        x = mix(g.n(0.5), (clk(1800), 0, sr), (slide(0.2), 0.04, sr)) if not end else \
            mix(g.n(0.7), (clk(1000, 0.07), 0, sr), (hp(g.noise(0.25), sr, 2000) * env_ad(g.n(0.25), sr, 0.01, 0.06) * 0.4, 0.12, sr))
    return finish(reverb(g, x, 0.25, 0.1, 5000), 0.8, sr=sr)


# ---------- footsteps ----------
SURFACES = ["Grass", "Dirt", "Rock", "Gravel", "Sand", "Snow", "Wood", "Metal", "Concrete", "Water"]


def footstep(g, surface, gait, land=False):
    sr = g.sr
    heavy = {"Walk": 0.6, "Run": 0.85, "Sprint": 1.0}.get(gait, 1.2 if land else 1.0)
    dur = 0.45 if land else 0.3
    n = g.n(dur)
    heel = lp(g.noise(dur), sr, 250 + 150 * heavy) * env_ad(n, sr, 0.004, 0.025 + 0.02 * heavy) * (1.5 if land else 1.0)
    if surface == "Grass":
        x = heel * 0.6 + grains(g, dur, 900, 0.002, 1500, 7000) * env_ad(n, sr, 0.01, 0.06) * 0.7 + hp(g.noise(dur), sr, 3000) * env_ad(n, sr, 0.02, 0.05) * 0.3
    elif surface == "Dirt":
        x = heel + grains(g, dur, 300, 0.002, 800, 4000) * env_exp(n, sr, 0.04) * 0.35
    elif surface == "Rock":
        x = heel * 0.6 + click(g, 0.004, 1500) * 0.8 + modal(g, dur, [g.r(900, 1300), g.r(1900, 2600)], [0.015, 0.01]) * 0.35 + grains(g, dur, 150, 0.0015, 2000, 7000) * env_exp(n, sr, 0.03) * 0.3
    elif surface == "Gravel":
        x = heel * 0.5 + grains(g, dur, 1800, 0.0025, 900, 6000) * env_ad(n, sr, 0.01, 0.07)
    elif surface == "Sand":
        x = heel * 0.6 + bp(g.noise(dur), sr, 400, 3000) * env_ad(n, sr, 0.015, 0.05) * 0.6
    elif surface == "Snow":
        x = heel * 0.5 + grains(g, dur, 2200, 0.0015, 1200, 5000) * env_ad(n, sr, 0.015, 0.06) * 1.1
    elif surface == "Wood":
        x = heel * 0.7 + modal(g, dur, [g.r(140, 190), g.r(320, 420), g.r(700, 900)], [0.05, 0.035, 0.02], [1, 0.6, 0.3]) * 0.9 + click(g, 0.003, 1200) * 0.3
    elif surface == "Metal":
        x = heel * 0.5 + modal(g, dur, [g.r(380, 460), g.r(1050, 1250), g.r(2300, 2700), g.r(3900, 4300)], [0.12, 0.08, 0.05, 0.03], [1, 0.7, 0.4, 0.2]) * 0.6 + click(g, 0.003, 2000) * 0.4
    elif surface == "Concrete":
        x = heel * 0.8 + click(g, 0.003, 1500) * 0.5 + grains(g, dur, 250, 0.002, 1500, 6000) * env_exp(n, sr, 0.03) * 0.35
    else:  # Water
        x = heel * 0.4 + bp(g.noise(dur), sr, 300, 4000) * env_ad(n, sr, 0.01, 0.08) * 0.8 + sum(
            sine(g, dur, g.r(500, 1400), g.r(900, 2500)) * env_ad(n, sr, 0.003, 0.02) * 0.3 for _ in range(3))
    x = lp(x, sr, 4000 + 6000 * heavy)
    return finish(reverb(g, x, 0.2, 0.06, 4000), 0.55 + 0.4 * heavy, sr=sr)


# ---------- impacts ----------
def impact(g, surface):
    sr = g.sr
    snap = click(g, 0.003, 2000)
    if surface in ("Flesh", "Head"):
        thud = lp(g.noise(0.15), sr, 900) * env_exp(g.n(0.15), sr, 0.025)
        squish = bp(g.noise(0.12), sr, 600, 2500) * env_ad(g.n(0.12), sr, 0.005, 0.03) * 0.5
        x = mix(g.n(0.3), (thud * 1.3, 0, sr), (squish, 0.003, sr))
        if surface == "Head":
            x = mix(g.n(0.35), (x, 0, sr), (modal(g, 0.1, [900, 1700], [0.02, 0.015]) * 0.4, 0, sr), (click(g, 0.004, 1500) * 0.8, 0, sr))
        return finish(x, 0.85, sr=sr)
    if surface == "Metal":
        x = snap * 0.8 + pad(modal(g, 0.5, [g.r(1200, 1600), g.r(2700, 3300), g.r(4800, 5600)], [0.15, 0.1, 0.06]), len(snap))
        x = mix(g.n(0.5), (snap, 0, sr), (modal(g, 0.5, [g.r(1200, 1600), g.r(2700, 3300), g.r(4800, 5600)], [0.15, 0.1, 0.06]) * 0.7, 0, sr))
        # ricochet whine sometimes
        if g.r(0, 1) > 0.5:
            x = mix(g.n(0.6), (x, 0, sr), (sine(g, 0.35, g.r(2500, 3500), g.r(1200, 1800)) * env_exp(g.n(0.35), sr, 0.12) * 0.25, 0.02, sr))
    elif surface == "Wood":
        x = mix(g.n(0.3), (snap, 0, sr), (modal(g, 0.25, [g.r(300, 450), g.r(800, 1100)], [0.04, 0.025]) * 0.8, 0, sr), (grains(g, 0.1, 300, 0.002, 1500, 6000) * 0.4, 0.005, sr))
    elif surface in ("Rock", "Concrete", "Gravel"):
        x = mix(g.n(0.35), (snap * 1.2, 0, sr), (grains(g, 0.25, 600, 0.002, 1200, 8000) * env_exp(g.n(0.25), sr, 0.06) * 0.6, 0.004, sr))
    elif surface == "Water":
        x = mix(g.n(0.35), (bp(g.noise(0.2), sr, 400, 5000) * env_ad(g.n(0.2), sr, 0.003, 0.05), 0, sr),
                (sine(g, 0.1, g.r(800, 1500), g.r(1500, 2500)) * env_exp(g.n(0.1), sr, 0.02) * 0.4, 0.01, sr))
    else:  # Dirt, Grass, Sand, Snow, Default
        x = mix(g.n(0.3), (snap * 0.5, 0, sr), (lp(g.noise(0.2), sr, 1500) * env_exp(g.n(0.2), sr, 0.03), 0, sr), (grains(g, 0.2, 300, 0.002, 600, 4000) * env_exp(g.n(0.2), sr, 0.05) * 0.5, 0.004, sr))
    return finish(reverb(g, x, 0.3, 0.12, 5000), 0.8, sr=sr)


def whiz(g):
    sr = g.sr
    d = 0.35
    crack = click(g, 0.002, 3000) * 1.2
    sweep = bp(g.noise(d), sr, 2000, 9000) * env_ad(g.n(d), sr, 0.06, 0.05)
    tone = sine(g, d, g.r(2800, 3600), g.r(900, 1300)) * env_ad(g.n(d), sr, 0.05, 0.06) * 0.3
    return finish(mix(g.n(0.5), (crack, 0.04, sr), (sweep, 0, sr), (tone, 0, sr)), 0.75, sr=sr)


# ---------- explosions ----------
EXPLOS = {
    #  id                size  flavour
    "Default":         (0.6,  None),
    "breach_charge":   (0.7,  None),
    "shaped_charge":   (1.0,  None),
    "slag_flask":      (0.5,  "fire"),
    "blast_pack":      (0.85, None),
    "apex_rocket":     (0.85, None),
    "slag_grenade":    (0.55, None),
    "shock_grenade":   (0.45, "shock"),
    "Grenade":         (0.55, None),
    "Mine":            (0.5,  None),
    "PhantomCache":    (0.6,  "fire"),
}


def explosion(g, kind, far=False):
    size, flav = EXPLOS[kind]
    sr = g.sr
    dur = (2.0 + 2.0 * size) if not far else (4.0 + 2.0 * size)
    n = g.n(dur)
    boom = sine(g, dur, 70 - 25 * size, 28) * env_ad(n, sr, 0.005, 0.25 + 0.35 * size)
    rumble = lp(g.noise(dur), sr, 180 + 120 * size, 3) * env_ad(n, sr, 0.01, 0.5 + 0.6 * size) * 2.0
    blast = lp(g.noise(0.6), sr, 4000) * env_exp(g.n(0.6), sr, 0.05 + 0.04 * size)
    crack = click(g, 0.006, 800) * 2
    debris = grains(g, 1.5, 60, 0.004, 1500, 7000) * env_exp(g.n(1.5), sr, 0.5) * 0.4
    parts = [(boom * 2.0, 0, sr), (rumble, 0, sr), (blast * 1.4, 0, sr), (crack, 0, sr), (debris, 0.15, sr)]
    if flav == "fire":
        parts.append((lp(g.noise(1.5), sr, 1500) * env_ad(g.n(1.5), sr, 0.05, 0.5) * 0.8, 0.02, sr))
        parts.append((grains(g, 1.0, 200, 0.002, 2500, 8000) * env_exp(g.n(1.0), sr, 0.3) * 0.3, 0.05, sr))   # glass / crackle
    if flav == "shock":
        parts.append((saw(g, 0.5, 900, 120) * env_exp(g.n(0.5), sr, 0.1) * 0.4, 0, sr))
        parts.append((grains(g, 0.6, 1200, 0.0015, 2000, 9000) * env_exp(g.n(0.6), sr, 0.15) * 0.6, 0, sr))
    x = mix(n, *parts)
    if far:
        x = lp(x, sr, 350 + 200 * size, 3)
        x = echo(g, x, [g.r(0.4, 0.7), g.r(1.0, 1.5), g.r(1.8, 2.4)], [0.6, 0.4, 0.25], 300)
        x = reverb(g, x, 3.0, 0.7, 400)
        return finish(x, 0.9, 0.4, sr=sr)
    x = echo(g, x, [g.r(0.15, 0.3), g.r(0.45, 0.7)], [0.35, 0.2], 1200)
    x = reverb(g, x, 1.5 + size, 0.4, 2000)
    return finish(x, 0.98, 0.3, sr=sr)


# ---------- generic one-shots ----------
def whoosh(g, dur=0.35, lo=400, hi=3500, level=0.7):
    sr = g.sr
    x = bp(g.noise(dur), sr, lo, hi) * env_ad(g.n(dur), sr, dur * 0.45, dur * 0.2)
    return finish(x, level, sr=sr)


def clank(g, f=900, dur=0.4, level=0.75, ring=1.0):
    sr = g.sr
    x = modal(g, dur, [f, f * 1.47, f * 2.31, f * 3.8], [0.08 * ring, 0.06 * ring, 0.04 * ring, 0.02 * ring], [1, 0.7, 0.4, 0.2])
    x = mix(g.n(dur), (x, 0, sr), (click(g, 0.003, 1500) * 0.6, 0, sr))
    return finish(reverb(g, x, 0.3, 0.12), level, sr=sr)


def knock(g, f=200, dur=0.3, level=0.75):
    sr = g.sr
    x = modal(g, dur, [f, f * 2.2, f * 3.9], [0.05, 0.03, 0.015], [1, 0.5, 0.25])
    x = mix(g.n(dur), (x, 0, sr), (lp(g.noise(0.05), sr, 1500) * env_exp(g.n(0.05), sr, 0.008), 0, sr))
    return finish(reverb(g, x, 0.25, 0.1), level, sr=sr)


def seq(g, total, *events):
    """events: (signal, start)"""
    return mix(g.n(total), *[(s, t, g.sr) for s, t in events])


def beep(g, f, dur=0.08, wave="sine", level=0.5):
    sr = g.sr
    osc = {"sine": sine, "square": square, "saw": saw}[wave](g, dur, f)
    x = osc * env_ad(g.n(dur), sr, 0.003, dur * 0.5)
    if wave != "sine":
        x = lp(x, sr, 5000)
    return x * level


def creak(g, dur=0.6, f0=300, f1=500, level=0.6):
    sr = g.sr
    t = g.t(dur)
    rate = 40 + 20 * np.sin(2 * np.pi * 3 * t)
    ph = np.cumsum(rate) / sr
    pulses = ((ph - np.floor(ph)) < 0.1).astype(float)
    src = pulses * (0.7 + 0.3 * g.noise(dur))
    x = np.zeros_like(src)
    for f in (f0, f1, f1 * 1.9):
        x += _spectrum_filter(src, sr, lambda fr, f=f: np.exp(-0.5 * ((fr - f) / (f / 10)) ** 2))
    x *= env_ad(g.n(dur), sr, dur * 0.2, dur * 0.4)
    return finish(x, level, sr=sr)


def hiss(g, dur, lo=2000, hi=9000, attack=0.02, decay=None, level=0.6):
    sr = g.sr
    decay = decay or dur * 0.3
    return finish(bp(g.noise(dur), sr, lo, hi) * env_ad(g.n(dur), sr, attack, decay), level, sr=sr)


def chime(g, notes, step=0.12, dur=0.6, level=0.5):
    sr = g.sr
    parts = []
    for i, f in enumerate(notes):
        tone = (sine(g, dur, f) + 0.3 * sine(g, dur, f * 2) + 0.1 * sine(g, dur, f * 3)) * env_ad(g.n(dur), sr, 0.005, dur * 0.35)
        parts.append((tone, i * step, sr))
    x = mix(g.n(dur + step * len(notes)), *parts)
    return finish(reverb(g, x, 0.6, 0.3, 6000), level, sr=sr)


def voice(g, kind):
    sr = g.sr
    if kind == "hurt":
        f0 = g.r(120, 170)
        x = formant_voice(g, g.r(0.18, 0.28), f0, f0 * 0.75, [(g.r(550, 750), 120, 1.0), (g.r(1100, 1400), 150, 0.6), (2600, 250, 0.25)])
        x = x * env_ad(len(x), sr, 0.01, 0.08)
        return finish(x, 0.6, sr=sr)
    if kind == "death":
        x = formant_voice(g, 0.9, 150, 80, [(650, 130, 1.0), (1100, 160, 0.5), (2500, 250, 0.2)], 0.3)
        x = x * env_ad(len(x), sr, 0.02, 0.4)
        thud = lp(g.noise(0.4), sr, 300) * env_exp(g.n(0.4), sr, 0.06) * 1.5
        return finish(seq(g, 1.6, (x, 0), (thud, 0.75)), 0.7, sr=sr)
    if kind == "downed":
        x = formant_voice(g, 0.6, 140, 95, [(600, 120, 1.0), (1000, 150, 0.5), (2400, 250, 0.2)], 0.25)
        x = x * env_ad(len(x), sr, 0.02, 0.25)
        thud = lp(g.noise(0.3), sr, 350) * env_exp(g.n(0.3), sr, 0.05)
        return finish(seq(g, 1.0, (thud * 1.2, 0), (x, 0.1)), 0.65, sr=sr)
    raise ValueError(kind)


def loop(g, dur, fn, level=0.6, xfade=0.3):
    """fn(g, dur) -> signal; returns a seamless loop"""
    x = fn(g, dur + xfade)
    return finish(make_loop(x, g.sr, xfade), level, sr=g.sr, loop=True)


def fire_bed(g, dur, crackle=150):
    sr = g.sr
    t = g.t(dur)
    roar = lp(g.noise(dur), sr, 500) * (0.7 + 0.3 * np.sin(2 * np.pi * 0.7 * t + g.r(0, 6)))
    return roar + grains(g, dur, crackle, 0.003, 1500, 7000) * 0.8


def motor(g, dur, f, grind=True):
    sr = g.sr
    t = g.t(dur)
    hum = sum((1.0 / k) * np.sin(2 * np.pi * f * k * t + g.r(0, 6)) for k in range(1, 7))
    x = hum * 0.5
    if grind:
        x += bp(g.noise(dur), sr, 600, 5000) * (0.6 + 0.4 * np.sin(2 * np.pi * 6 * t)) * 0.6
        x += grains(g, dur, 80, 0.004, 1500, 6000) * 0.5
    return x


def rotor(g, dur, f=180, blade=4):
    sr = g.sr
    t = g.t(dur)
    am = 0.6 + 0.4 * np.abs(np.sin(np.pi * f / blade * t))
    buzz = sum(np.sin(2 * np.pi * f * k * t) / k for k in range(1, 6))
    return buzz * 0.4 * am + bp(g.noise(dur), sr, 400, 4000) * am * 0.5


def engine(g, dur, f=55, roar=1.0):
    sr = g.sr
    t = g.t(dur)
    wob = 1 + 0.02 * np.sin(2 * np.pi * 0.3 * t)
    ph = np.cumsum(f * wob) / sr
    hum = sum(np.sin(2 * np.pi * k * ph) / k for k in range(1, 9))
    return hum * 0.5 + lp(g.noise(dur), sr, 900, 3) * roar * 1.5


def siren(g, dur):
    sr = g.sr
    t = g.t(dur)
    f = 750 + 350 * np.sin(2 * np.pi * t / dur)   # one rise/fall per loop
    ph = np.cumsum(f) / sr
    x = np.sign(np.sin(2 * np.pi * ph)) * 0.5 + np.sin(2 * np.pi * ph * 2) * 0.3
    return lp(x, sr, 4000)


def horn(g, dur=3.0):
    sr = g.sr
    n = g.n(dur)
    x = saw(g, dur, 98) + saw(g, dur, 123) * 0.8 + saw(g, dur, 147) * 0.5
    x = peak(lp(x, sr, 1500), sr, 400, 3, 2)
    x *= env_ad(n, sr, 0.15, dur * 0.5)
    return finish(reverb(g, x, 3.0, 0.5, 1500), 0.9, sr=sr)


# =====================================================================================
#  The cue list: (cue, variations, sample rate, recipe(g, i) -> signal)
# =====================================================================================

def cue_list():
    L = []

    def add(cue, variations, sr, fn):
        L.append((cue, variations, sr, fn))

    # ---- guns
    for gun in GUNS:
        variations = 2 if GUNS[gun][0] in ("rail", "harpoon", "launcher", "air", "slag") else 3
        add("Gun_%s_Fire" % gun, variations, SR_HI, lambda g, i, gun=gun: gun_fire(g, gun))
        add("Gun_%s_Fire_Far" % gun, 2, SR_FAR, lambda g, i, gun=gun: gun_fire(g, gun, far=True))
        if gun != "apex_launcher":
            add("Gun_%s_ReloadStart" % gun, 1, SR_LO, lambda g, i, gun=gun: gun_reload(g, gun, False))
            add("Gun_%s_ReloadEnd" % gun, 1, SR_LO, lambda g, i, gun=gun: gun_reload(g, gun, True))
    add("Gun_Default_FireSuppressed", 3, SR_HI, lambda g, i: gun_fire(g, "Default", suppressed=True))
    add("Gun_Default_FireSuppressed_Far", 1, SR_FAR, lambda g, i: finish(lp(gun_fire(g, "Default", suppressed=True), g.sr, 600), 0.5, sr=g.sr))
    add("Gun_Default_Dry", 2, SR_LO, lambda g, i: finish(modal(g, 0.12, [2600, 4100], [0.01, 0.008]) + click(g, 0.002, 3000) * 0.5, 0.5, sr=g.sr))
    add("Gun_Default_Equip", 2, SR_LO, lambda g, i: finish(seq(g, 0.5, (bp(g.noise(0.2), g.sr, 600, 4000) * env_ad(g.n(0.2), g.sr, 0.05, 0.05) * 0.4, 0), (modal(g, 0.1, [1500, 2600], [0.02, 0.015]), 0.18), (modal(g, 0.1, [1200, 2200], [0.02, 0.015]), 0.3)), 0.55, sr=g.sr))
    add("Gun_kinetic_0_Blowback", 1, SR_LO, lambda g, i: whoosh(g, 0.5, 200, 1500, 0.8))

    # ---- footsteps and movement
    for s in SURFACES:
        for gait in ("Walk", "Run", "Sprint"):
            add("Foot_%s_%s" % (s, gait), 4, SR_LO, lambda g, i, s=s, gait=gait: footstep(g, s, gait))
        add("Move_Land_%s" % s, 2, SR_LO, lambda g, i, s=s: footstep(g, s, "Land", land=True))
    add("Move_Jump", 3, SR_LO, lambda g, i: finish(seq(g, 0.4, (bp(g.noise(0.25), g.sr, 500, 3500) * env_ad(g.n(0.25), g.sr, 0.03, 0.06) * 0.5, 0), (lp(g.noise(0.08), g.sr, 400) * env_exp(g.n(0.08), g.sr, 0.015), 0)), 0.5, sr=g.sr))
    add("Move_Mantle", 2, SR_LO, lambda g, i: finish(seq(g, 0.6, (lp(g.noise(0.1), g.sr, 600) * env_exp(g.n(0.1), g.sr, 0.02), 0), (bp(g.noise(0.35), g.sr, 400, 3000) * env_ad(g.n(0.35), g.sr, 0.1, 0.1) * 0.5, 0.05)), 0.55, sr=g.sr))
    add("Move_Slide_Start", 2, SR_LO, lambda g, i: whoosh(g, 0.45, 300, 3000, 0.6))
    add("Move_Slide_Loop", 1, SR_LO, lambda g, i: loop(g, 2.0, lambda g, d: bp(g.noise(d), g.sr, 300, 3000) + grains(g, d, 400, 0.002, 1000, 5000) * 0.5, 0.5))
    add("Move_Swim", 3, SR_LO, lambda g, i: finish(seq(g, 0.7, (bp(g.noise(0.5), g.sr, 300, 3000) * env_ad(g.n(0.5), g.sr, 0.15, 0.15), 0), *[(sine(g, 0.06, g.r(500, 1200), g.r(900, 2000)) * env_exp(g.n(0.06), g.sr, 0.015) * 0.3, 0.1 + 0.07 * k) for k in range(4)]), 0.5, sr=g.sr))

    # ---- impacts
    for s in SURFACES + ["Flesh", "Head", "Default"]:
        add("Impact_%s" % s, 3 if s not in ("Default", "Head") else 2, SR_HI, lambda g, i, s=s: impact(g, s))
    add("Whiz_Default", 3, SR_HI, lambda g, i: whiz(g))
    add("Impact_Arc_Chain", 2, SR_LO, lambda g, i: finish(saw(g, 0.25, 1400, 300) * env_exp(g.n(0.25), g.sr, 0.06) + grains(g, 0.25, 1500, 0.0015, 2000, 9000), 0.6, sr=g.sr))
    add("Impact_Rail_Pierce", 1, SR_HI, lambda g, i: finish(seq(g, 0.6, (impact(g, "Flesh"), 0), (sine(g, 0.4, 4000, 900) * env_exp(g.n(0.4), g.sr, 0.1) * 0.4, 0)), 0.8, sr=g.sr))
    add("Impact_Cinder_Ignite", 1, SR_LO, lambda g, i: finish(lp(g.noise(0.8), g.sr, 1500) * env_ad(g.n(0.8), g.sr, 0.05, 0.25) + grains(g, 0.8, 200, 0.002, 2000, 8000) * 0.4, 0.6, sr=g.sr))
    add("Impact_Jolt_Zap", 1, SR_LO, lambda g, i: finish(square(g, 0.3, 120) * 0.3 * env_exp(g.n(0.3), g.sr, 0.08) + grains(g, 0.3, 1200, 0.0015, 2000, 9000), 0.6, sr=g.sr))
    add("Impact_Harpoon_Yank", 1, SR_LO, lambda g, i: finish(seq(g, 0.6, (modal(g, 0.5, [140, 290], [0.2, 0.1]), 0), (whoosh(g, 0.4, 300, 2000), 0.05)), 0.7, sr=g.sr))

    # ---- explosions
    for k in EXPLOS:
        add("Explo_%s" % k, 2, SR_HI, lambda g, i, k=k: explosion(g, k))
        add("Explo_%s_Far" % k, 1, SR_FAR, lambda g, i, k=k: explosion(g, k, far=True))

    # ---- body, shields, healing, items
    add("Body_Hurt", 4, SR_LO, lambda g, i: voice(g, "hurt"))
    add("Body_Death", 2, SR_LO, lambda g, i: voice(g, "death"))
    add("Body_Downed", 2, SR_LO, lambda g, i: voice(g, "downed"))
    add("Body_Finisher_Start", 1, SR_LO, lambda g, i: finish(sine(g, 1.0, 90, 50) * env_ad(g.n(1.0), g.sr, 0.3, 0.3) + bp(g.noise(1.0), g.sr, 200, 1500) * env_ad(g.n(1.0), g.sr, 0.4, 0.3) * 0.4, 0.6, sr=g.sr))
    add("Shield_Hit", 3, SR_LO, lambda g, i: finish(sine(g, 0.25, g.r(1800, 2400), g.r(900, 1200)) * env_exp(g.n(0.25), g.sr, 0.05) + hp(g.noise(0.15), g.sr, 4000) * env_exp(g.n(0.15), g.sr, 0.02) * 0.6, 0.6, sr=g.sr))
    add("Shield_Break", 1, SR_LO, lambda g, i: finish(seq(g, 1.0, (grains(g, 0.8, 900, 0.002, 2500, 10000) * env_exp(g.n(0.8), g.sr, 0.25), 0), (sine(g, 0.6, 2400, 300) * env_exp(g.n(0.6), g.sr, 0.15) * 0.5, 0), (lp(g.noise(0.3), g.sr, 400) * env_exp(g.n(0.3), g.sr, 0.05), 0)), 0.75, sr=g.sr))
    add("Shield_Cell", 1, SR_LO, lambda g, i: finish(seq(g, 3.0, (modal(g, 0.1, [1800, 2900], [0.02, 0.015]), 0), (sine(g, 2.6, 300, 1500) * env_ad(g.n(2.6), g.sr, 2.3, 0.1) * 0.35, 0.1), (beep(g, 1500, 0.15), 2.7)), 0.55, sr=g.sr))
    add("Shield_Battery", 1, SR_LO, lambda g, i: finish(seq(g, 5.0, (modal(g, 0.12, [1400, 2500], [0.03, 0.02]), 0), (sine(g, 4.5, 200, 1800) * env_ad(g.n(4.5), g.sr, 4.2, 0.1) * 0.35 + sine(g, 4.5, 301, 2700) * env_ad(g.n(4.5), g.sr, 4.2, 0.1) * 0.15, 0.1), (chime(g, [1320, 1760], 0.08, 0.3), 4.6)), 0.55, sr=g.sr))
    add("Heal_Bandage", 1, SR_LO, lambda g, i: finish(seq(g, 2.0, *[(bp(g.noise(0.18), g.sr, 1000, 6000) * env_ad(g.n(0.18), g.sr, 0.02, 0.05) * (1.0 - 0.15 * k), 0.15 + 0.35 * k) for k in range(5)]), 0.5, sr=g.sr))
    add("Heal_Syringe", 1, SR_LO, lambda g, i: finish(seq(g, 1.0, (modal(g, 0.08, [2200, 3500], [0.015, 0.01]), 0), (hiss(g, 0.5, 3000, 9000, 0.05), 0.1)), 0.5, sr=g.sr))
    add("Heal_Medkit", 1, SR_LO, lambda g, i: finish(seq(g, 1.5, (bp(g.noise(0.3), g.sr, 1500, 6000) * env_ad(g.n(0.3), g.sr, 0.05, 0.1) * 0.6, 0), (hiss(g, 0.7, 2000, 8000, 0.05), 0.4)), 0.55, sr=g.sr))
    add("Heal_Injector", 1, SR_LO, lambda g, i: finish(seq(g, 2.5, (hiss(g, 0.6, 2000, 9000, 0.02), 0), (sine(g, 1.8, 300, 1200) * env_ad(g.n(1.8), g.sr, 1.5, 0.2) * 0.4, 0.3), (chime(g, [880, 1320, 1760], 0.08, 0.4), 2.0)), 0.55, sr=g.sr))
    add("Heal_Revive_Start", 1, SR_LO, lambda g, i: finish(seq(g, 1.0, (bp(g.noise(0.4), g.sr, 500, 3000) * env_ad(g.n(0.4), g.sr, 0.1, 0.1) * 0.5, 0), (sine(g, 0.6, 400, 800) * env_ad(g.n(0.6), g.sr, 0.3, 0.2) * 0.3, 0.3)), 0.5, sr=g.sr))
    add("Heal_Revived", 1, SR_LO, lambda g, i: chime(g, [523, 659, 784, 1047], 0.09, 0.5, 0.5))
    add("Item_Eat", 2, SR_LO, lambda g, i: finish(seq(g, 1.4, *[(grains(g, 0.15, 900, 0.002, 800, 5000) * env_ad(g.n(0.15), g.sr, 0.01, 0.05), 0.05 + 0.4 * k) for k in range(3)]), 0.5, sr=g.sr))
    add("Item_Drink", 2, SR_LO, lambda g, i: finish(seq(g, 1.4, *[(sine(g, 0.12, g.r(180, 260), g.r(300, 420)) * env_ad(g.n(0.12), g.sr, 0.01, 0.04) + lp(g.noise(0.12), g.sr, 600) * env_ad(g.n(0.12), g.sr, 0.01, 0.03) * 0.5, 0.1 + 0.38 * k) for k in range(3)]), 0.5, sr=g.sr))
    add("Item_FuelCanister", 1, SR_LO, lambda g, i: finish(seq(g, 1.2, (modal(g, 0.1, [1500, 2500], [0.02, 0.015]), 0), (hiss(g, 0.8, 1500, 7000, 0.05), 0.1)), 0.55, sr=g.sr))
    add("Item_Pickup", 3, SR_LO, lambda g, i: finish(seq(g, 0.35, (bp(g.noise(0.15), g.sr, 800, 5000) * env_ad(g.n(0.15), g.sr, 0.02, 0.04) * 0.6, 0), (modal(g, 0.1, [g.r(1200, 2000)], [0.02]) * 0.5, 0.08)), 0.5, sr=g.sr))
    add("Item_Drop", 2, SR_LO, lambda g, i: finish(seq(g, 0.4, (whoosh(g, 0.15, 500, 3000) * 0.4, 0), (lp(g.noise(0.1), g.sr, 800) * env_exp(g.n(0.1), g.sr, 0.02), 0.15)), 0.5, sr=g.sr))

    # ---- 2D feedback
    add("Hit_Marker", 1, SR_LO, lambda g, i: finish(seq(g, 0.1, (click(g, 0.004, 2500), 0), (beep(g, 3200, 0.03), 0)), 0.45, sr=g.sr))
    add("Hit_Headshot", 1, SR_LO, lambda g, i: finish(seq(g, 0.3, (click(g, 0.004, 2500), 0), (beep(g, 4200, 0.12) + beep(g, 6300, 0.08, level=0.2), 0)), 0.5, sr=g.sr))
    add("Hit_Shield", 1, SR_LO, lambda g, i: finish(beep(g, 2400, 0.06) + beep(g, 3600, 0.04, level=0.25), 0.4, sr=g.sr))
    add("Hit_ShieldBreak", 1, SR_LO, lambda g, i: finish(seq(g, 0.5, (grains(g, 0.3, 1200, 0.0015, 3000, 10000) * env_exp(g.n(0.3), g.sr, 0.08), 0), (beep(g, 1800, 0.1), 0)), 0.55, sr=g.sr))
    add("Hit_Kill", 1, SR_LO, lambda g, i: finish(seq(g, 0.6, (beep(g, 1600, 0.1), 0), (beep(g, 1100, 0.18), 0.09), (lp(g.noise(0.15), g.sr, 300) * env_exp(g.n(0.15), g.sr, 0.03), 0)), 0.55, sr=g.sr))
    add("Hit_Downed", 1, SR_LO, lambda g, i: finish(seq(g, 0.5, (beep(g, 900, 0.1, "square"), 0), (beep(g, 700, 0.15, "square"), 0.1)), 0.45, sr=g.sr))
    add("Hit_Taken", 2, SR_LO, lambda g, i: finish(lp(g.noise(0.15), g.sr, 250) * env_exp(g.n(0.15), g.sr, 0.03) + sine(g, 0.15, 90, 50) * env_exp(g.n(0.15), g.sr, 0.04), 0.5, sr=g.sr))
    add("Hit_TakenShield", 2, SR_LO, lambda g, i: finish(beep(g, 1600, 0.08) + lp(g.noise(0.08), g.sr, 400) * env_exp(g.n(0.08), g.sr, 0.02) * 0.5, 0.4, sr=g.sr))

    # ---- gathering
    add("Melee_Swing", 3, SR_LO, lambda g, i: whoosh(g, 0.3, 500, 3000, 0.5))
    add("Gather_Tree_Hit", 3, SR_LO, lambda g, i: finish(seq(g, 0.6, (knock(g, g.r(150, 210), 0.5), 0), (grains(g, 0.1, 400, 0.002, 1500, 6000) * 0.4, 0.005)), 0.8, sr=g.sr))
    add("Gather_Tree_WeakSpot", 2, SR_LO, lambda g, i: finish(seq(g, 0.6, (knock(g, g.r(230, 280), 0.5), 0), (click(g, 0.004, 1500), 0), (grains(g, 0.15, 600, 0.002, 1500, 7000) * 0.6, 0.005)), 0.85, sr=g.sr))
    add("Gather_Tree_Fall", 1, SR_LO, lambda g, i: finish(seq(g, 4.0, (creak(g, 1.5, 180, 320), 0), (lp(g.noise(1.5), g.sr, 400) * env_ad(g.n(1.5), g.sr, 0.02, 0.4) * 1.5, 1.6), (grains(g, 1.5, 300, 0.003, 800, 5000) * env_exp(g.n(1.5), g.sr, 0.4) * 0.5, 1.6)), 0.85, sr=g.sr))
    add("Gather_Ore_Hit", 3, SR_LO, lambda g, i: finish(seq(g, 0.5, (clank(g, g.r(1400, 1900), 0.4, 0.8, 0.6), 0), (grains(g, 0.2, 500, 0.002, 1000, 6000) * 0.5, 0.005)), 0.8, sr=g.sr))
    add("Gather_Ore_WeakSpot", 2, SR_LO, lambda g, i: finish(seq(g, 0.7, (clank(g, g.r(2200, 2600), 0.6, 0.8, 1.2), 0), (grains(g, 0.25, 900, 0.002, 1000, 7000) * 0.6, 0.005)), 0.85, sr=g.sr))
    add("Gather_Ore_Break", 1, SR_LO, lambda g, i: finish(seq(g, 2.0, (lp(g.noise(0.6), g.sr, 500) * env_exp(g.n(0.6), g.sr, 0.12) * 1.3, 0), (grains(g, 1.5, 500, 0.004, 500, 5000) * env_exp(g.n(1.5), g.sr, 0.4), 0.02)), 0.85, sr=g.sr))
    add("Gather_Cactus_Hit", 2, SR_LO, lambda g, i: finish(lp(g.noise(0.2), g.sr, 1200) * env_exp(g.n(0.2), g.sr, 0.03) + bp(g.noise(0.2), g.sr, 800, 3000) * env_ad(g.n(0.2), g.sr, 0.01, 0.04) * 0.4, 0.7, sr=g.sr))
    add("Gather_Cactus_WeakSpot", 1, SR_LO, lambda g, i: finish(lp(g.noise(0.25), g.sr, 1800) * env_exp(g.n(0.25), g.sr, 0.04) + click(g, 0.003, 1500) * 0.5, 0.75, sr=g.sr))
    add("Gather_Cactus_Break", 1, SR_LO, lambda g, i: finish(lp(g.noise(0.8), g.sr, 900) * env_ad(g.n(0.8), g.sr, 0.01, 0.2) + grains(g, 0.8, 200, 0.003, 600, 3000) * 0.5, 0.75, sr=g.sr))
    add("Gather_Pick", 2, SR_LO, lambda g, i: finish(seq(g, 0.5, (grains(g, 0.3, 700, 0.002, 1500, 7000) * env_ad(g.n(0.3), g.sr, 0.05, 0.08), 0), (lp(g.noise(0.06), g.sr, 1500) * env_exp(g.n(0.06), g.sr, 0.01), 0.25)), 0.5, sr=g.sr))

    # ---- building, doors, locks
    add("Build_Place_Twig", 2, SR_LO, lambda g, i: finish(seq(g, 0.7, *[(knock(g, g.r(300, 500), 0.2, 0.5), 0.07 * k) for k in range(5)]), 0.6, sr=g.sr))
    add("Build_Place_Wood", 2, SR_LO, lambda g, i: finish(seq(g, 0.9, (knock(g, 170, 0.4), 0), (knock(g, 190, 0.4), 0.3)), 0.7, sr=g.sr))
    add("Build_Place_Metal", 2, SR_LO, lambda g, i: clank(g, g.r(500, 650), 0.8, 0.75))
    add("Build_Upgrade_Twig", 1, SR_LO, lambda g, i: finish(knock(g, 400, 0.3), 0.6, sr=g.sr))
    add("Build_Upgrade_Wood", 1, SR_LO, lambda g, i: finish(seq(g, 1.0, *[(knock(g, 180 + 10 * k, 0.3), 0.22 * k) for k in range(3)]), 0.75, sr=g.sr))
    add("Build_Upgrade_Stone", 1, SR_LO, lambda g, i: finish(seq(g, 1.2, (lp(g.noise(0.4), g.sr, 500) * env_exp(g.n(0.4), g.sr, 0.08) * 1.4, 0), (grains(g, 0.8, 400, 0.003, 600, 5000) * env_exp(g.n(0.8), g.sr, 0.3) * 0.6, 0.05)), 0.8, sr=g.sr))
    add("Build_Upgrade_Metal", 1, SR_LO, lambda g, i: finish(seq(g, 1.2, (clank(g, 600, 0.7), 0), (clank(g, 900, 0.3, 0.5), 0.35), (clank(g, 950, 0.3, 0.5), 0.55)), 0.8, sr=g.sr))
    add("Build_Upgrade_Armored", 1, SR_LO, lambda g, i: finish(seq(g, 1.4, (clank(g, 300, 1.0, 0.9, 1.5), 0), (clank(g, 320, 1.0, 0.9, 1.5), 0.45)), 0.85, sr=g.sr))
    for grade, f, mat in (("Twig", 420, "wood"), ("Wood", 180, "wood"), ("Stone", 0, "stone"), ("Metal", 520, "metal"), ("Armored", 300, "metal")):
        if mat == "wood":
            hitf = lambda g, i, f=f: finish(seq(g, 0.6, (knock(g, f, 0.5), 0), (grains(g, 0.3, 300, 0.003, 800, 5000) * 0.4, 0.01)), 0.8, sr=g.sr)
            colf = lambda g, i, f=f: finish(seq(g, 3.0, *[(knock(g, g.r(f * 0.7, f * 1.3), 0.5), g.r(0, 1.2)) for _ in range(10)], (lp(g.noise(2.0), g.sr, 500) * env_ad(g.n(2.0), g.sr, 0.02, 0.6), 0)), 0.85, sr=g.sr)
        elif mat == "stone":
            hitf = lambda g, i: finish(lp(g.noise(0.5), g.sr, 600) * env_exp(g.n(0.5), g.sr, 0.08) * 1.4 + grains(g, 0.5, 500, 0.003, 800, 6000) * env_exp(g.n(0.5), g.sr, 0.15) * 0.5, 0.8, sr=g.sr)
            colf = lambda g, i: finish(lp(g.noise(3.0), g.sr, 400, 3) * env_ad(g.n(3.0), g.sr, 0.02, 0.9) * 2 + grains(g, 3.0, 400, 0.005, 500, 5000) * env_exp(g.n(3.0), g.sr, 0.8), 0.9, sr=g.sr)
        else:
            hitf = lambda g, i, f=f: clank(g, g.r(f * 0.9, f * 1.1), 0.8, 0.85, 1.4)
            colf = lambda g, i, f=f: finish(seq(g, 3.0, *[(clank(g, g.r(f * 0.6, f * 1.4), 0.8, 0.7), g.r(0, 1.0)) for _ in range(7)], (lp(g.noise(2.0), g.sr, 400) * env_ad(g.n(2.0), g.sr, 0.02, 0.6), 0)), 0.85, sr=g.sr)
        add("Build_Hit_%s" % grade, 2, SR_LO, hitf)
        add("Build_Collapse_%s" % grade, 1, SR_LO, colf)
    add("Build_Deploy", 2, SR_LO, lambda g, i: finish(seq(g, 0.6, (lp(g.noise(0.15), g.sr, 600) * env_exp(g.n(0.15), g.sr, 0.03) * 1.3, 0), (knock(g, 250, 0.3, 0.4), 0.02)), 0.7, sr=g.sr))
    add("Build_Pickup", 1, SR_LO, lambda g, i: finish(seq(g, 0.6, (whoosh(g, 0.3, 400, 2500), 0), (modal(g, 0.15, [900, 1600], [0.03, 0.02]) * 0.6, 0.25)), 0.6, sr=g.sr))
    add("Build_Cupboard_Auth", 1, SR_LO, lambda g, i: finish(seq(g, 0.7, (modal(g, 0.1, [1500, 2600], [0.02, 0.015]), 0), (chime(g, [784, 1175], 0.08, 0.35), 0.1)), 0.5, sr=g.sr))
    for kind, f0, f1, heavy in (("Wood", 260, 520, 0.6), ("Metal", 500, 900, 0.9), ("Gate", 150, 300, 1.2)):
        add("Door_Open_%s" % kind, 2, SR_LO, lambda g, i, f0=f0, f1=f1, heavy=heavy: finish(seq(g, 1.2, (modal(g, 0.08, [1500, 2400], [0.02, 0.015]), 0), (creak(g, 0.7 * heavy + 0.2, f0, f1, 0.5), 0.05)), 0.6, sr=g.sr))
        add("Door_Close_%s" % kind, 2, SR_LO, lambda g, i, f0=f0, heavy=heavy: finish(seq(g, 1.0, (creak(g, 0.4, f0 * 1.2, f0 * 2, 0.3), 0), (knock(g, f0 * 0.6, 0.5, 0.8) * heavy + (clank(g, 700, 0.3, 0.4) if heavy > 0.8 else 0), 0.35), (modal(g, 0.08, [1800, 2900], [0.02, 0.015]) * 0.5, 0.45)), 0.75, sr=g.sr))
    add("Door_Open_Garage", 1, SR_LO, lambda g, i: finish(motor(g, 1.4, 70) * env_ad(g.n(1.4), g.sr, 0.1, 0.5) + grains(g, 1.4, 300, 0.004, 500, 4000) * 0.6, 0.7, sr=g.sr))
    add("Door_Close_Garage", 1, SR_LO, lambda g, i: finish(seq(g, 1.6, (motor(g, 1.2, 65) * env_ad(g.n(1.2), g.sr, 0.1, 0.4) + grains(g, 1.2, 300, 0.004, 500, 4000) * 0.6, 0), (clank(g, 350, 0.5, 0.8), 1.15)), 0.75, sr=g.sr))
    add("Lock_Denied", 1, SR_LO, lambda g, i: finish(seq(g, 0.5, (beep(g, 220, 0.15, "square"), 0), (beep(g, 180, 0.2, "square"), 0.18)), 0.5, sr=g.sr))
    add("Lock_Attach", 1, SR_LO, lambda g, i: finish(seq(g, 0.5, (modal(g, 0.1, [1300, 2400], [0.02, 0.015]), 0), (modal(g, 0.1, [1700, 2900], [0.02, 0.015]), 0.15)), 0.55, sr=g.sr))
    add("Lock_Code_Accept", 1, SR_LO, lambda g, i: finish(seq(g, 0.4, (beep(g, 1200, 0.08), 0), (beep(g, 1600, 0.12), 0.1)), 0.5, sr=g.sr))
    add("Lock_Code_Wrong", 1, SR_LO, lambda g, i: finish(seq(g, 0.6, (beep(g, 300, 0.35, "square"), 0), (hp(g.noise(0.2), g.sr, 3000) * env_exp(g.n(0.2), g.sr, 0.05) * 0.4, 0)), 0.5, sr=g.sr))
    add("Lock_Code_Set", 1, SR_LO, lambda g, i: finish(seq(g, 0.5, *[(beep(g, 1400, 0.06), 0.1 * k) for k in range(3)]), 0.5, sr=g.sr))
    add("Lock_Lock", 1, SR_LO, lambda g, i: finish(modal(g, 0.15, [900, 1700, 2600], [0.03, 0.02, 0.015]) + lp(g.noise(0.1), g.sr, 1500) * env_exp(g.n(0.1), g.sr, 0.015) * 0.6, 0.55, sr=g.sr))
    add("Lock_Unlock", 1, SR_LO, lambda g, i: finish(modal(g, 0.1, [1600, 2700], [0.02, 0.015]), 0.5, sr=g.sr))
    add("Lock_Remove", 1, SR_LO, lambda g, i: finish(seq(g, 0.8, *[(modal(g, 0.05, [2000 + 80 * k], [0.01]) * 0.5, 0.08 * k) for k in range(6)]), 0.5, sr=g.sr))
    add("Lock_Key_Made", 1, SR_LO, lambda g, i: finish(seq(g, 0.6, *[(modal(g, 0.2, [g.r(2500, 4000), g.r(5000, 6500)], [0.05, 0.03]) * 0.5, 0.05 * k) for k in range(5)]), 0.5, sr=g.sr))

    # ---- containers
    add("Box_Open", 2, SR_LO, lambda g, i: finish(seq(g, 0.7, (creak(g, 0.35, 350, 700, 0.4), 0), (knock(g, 220, 0.3, 0.4), 0.3)), 0.6, sr=g.sr))
    add("Box_Close", 2, SR_LO, lambda g, i: knock(g, 160, 0.4, 0.7))
    add("Furnace_Open", 1, SR_LO, lambda g, i: finish(seq(g, 0.8, (creak(g, 0.5, 500, 900, 0.4), 0), (clank(g, 400, 0.3, 0.4), 0.45)), 0.6, sr=g.sr))
    add("Furnace_Close", 1, SR_LO, lambda g, i: clank(g, 380, 0.6, 0.7))
    add("Loot_Open_Bag", 1, SR_LO, lambda g, i: finish(bp(g.noise(0.5), g.sr, 500, 4000) * env_ad(g.n(0.5), g.sr, 0.1, 0.15), 0.5, sr=g.sr))
    add("Loot_Open_Military", 1, SR_LO, lambda g, i: finish(seq(g, 0.9, (modal(g, 0.1, [1500, 2500], [0.02, 0.015]), 0), (modal(g, 0.1, [1450, 2450], [0.02, 0.015]), 0.12), (creak(g, 0.4, 500, 900, 0.3), 0.3)), 0.6, sr=g.sr))
    add("Loot_Close_Military", 1, SR_LO, lambda g, i: clank(g, 450, 0.5, 0.65))
    add("Loot_Open_Crate", 2, SR_LO, lambda g, i: finish(seq(g, 0.6, (knock(g, 300, 0.2, 0.4), 0), (creak(g, 0.3, 400, 800, 0.3), 0.08)), 0.55, sr=g.sr))
    add("Loot_Close_Crate", 1, SR_LO, lambda g, i: knock(g, 200, 0.3, 0.6))
    add("Loot_Open", 1, SR_LO, lambda g, i: finish(seq(g, 0.5, (modal(g, 0.1, [1200, 2000], [0.02, 0.015]), 0), (bp(g.noise(0.2), g.sr, 700, 4000) * env_ad(g.n(0.2), g.sr, 0.05, 0.05) * 0.4, 0.05)), 0.5, sr=g.sr))
    add("Loot_Close", 1, SR_LO, lambda g, i: knock(g, 250, 0.25, 0.5))
    add("Loot_Barrel_Hit", 3, SR_LO, lambda g, i: finish(modal(g, 0.6, [g.r(110, 140), g.r(270, 320), g.r(560, 640), 1300], [0.2, 0.15, 0.08, 0.04], [1, 0.6, 0.3, 0.15]) + click(g, 0.003, 1500) * 0.4, 0.8, sr=g.sr))
    add("Loot_Barrel_Break", 1, SR_LO, lambda g, i: finish(seq(g, 1.5, (modal(g, 0.8, [100, 250, 520], [0.25, 0.15, 0.08]), 0), (grains(g, 1.0, 200, 0.004, 600, 5000) * env_exp(g.n(1.0), g.sr, 0.3), 0.02), *[(clank(g, g.r(600, 1400), 0.3, 0.3), g.r(0.1, 0.8)) for _ in range(4)]), 0.85, sr=g.sr))

    # ---- crafting, furnace, shredder
    add("Craft_Learn", 1, SR_LO, lambda g, i: finish(seq(g, 1.0, (bp(g.noise(0.3), g.sr, 1500, 6000) * env_ad(g.n(0.3), g.sr, 0.05, 0.08) * 0.4, 0), (chime(g, [659, 880, 1318], 0.1, 0.5), 0.2)), 0.5, sr=g.sr))
    add("Craft_Start", 2, SR_LO, lambda g, i: finish(seq(g, 0.8, *[(clank(g, g.r(900, 1600), 0.2, 0.4, 0.5), 0.15 * k) for k in range(3)]), 0.5, sr=g.sr))
    add("Craft_Done", 1, SR_LO, lambda g, i: chime(g, [1046, 1568], 0.07, 0.4, 0.45))
    add("Bench_Open", 1, SR_LO, lambda g, i: finish(seq(g, 0.8, *[(clank(g, g.r(800, 1800), 0.25, 0.4, 0.5), g.r(0, 0.4)) for _ in range(4)]), 0.55, sr=g.sr))
    add("Furnace_Ignite", 1, SR_LO, lambda g, i: finish(lp(g.noise(1.0), g.sr, 800) * env_ad(g.n(1.0), g.sr, 0.15, 0.3) + grains(g, 1.0, 150, 0.003, 1500, 6000) * 0.4, 0.7, sr=g.sr))
    add("Furnace_Extinguish", 1, SR_LO, lambda g, i: hiss(g, 1.2, 1500, 8000, 0.02, 0.35, 0.55))
    add("Furnace_Loop", 1, SR_LO, lambda g, i: loop(g, 4.0, lambda g, d: fire_bed(g, d), 0.6))
    add("Shredder_Start", 1, SR_LO, lambda g, i: finish(motor(g, 1.4, 60) * np.linspace(0.2, 1, g.n(1.4)), 0.7, sr=g.sr))
    add("Shredder_Stop", 1, SR_LO, lambda g, i: finish(motor(g, 1.4, 60, False) * np.linspace(1, 0, g.n(1.4)) ** 2, 0.6, sr=g.sr))
    add("Shredder_Loop", 1, SR_LO, lambda g, i: loop(g, 3.0, lambda g, d: motor(g, d, 60), 0.65))
    add("Shredder_Output", 2, SR_LO, lambda g, i: finish(seq(g, 0.7, *[(clank(g, g.r(900, 2200), 0.25, 0.35, 0.5), g.r(0, 0.3)) for _ in range(5)]), 0.6, sr=g.sr))

    # ---- explosives and throwables
    add("Charge_Place", 1, SR_LO, lambda g, i: finish(seq(g, 0.5, (lp(g.noise(0.1), g.sr, 900) * env_exp(g.n(0.1), g.sr, 0.02) * 1.2, 0), (beep(g, 2000, 0.06), 0.15)), 0.6, sr=g.sr))
    add("Charge_Fuse_Loop", 1, SR_LO, lambda g, i: finish(pad(beep(g, 2200, 0.07) + beep(g, 4400, 0.05, level=0.15), g.n(1.0)), 0.6, sr=g.sr, loop=True))
    add("Charge_Ignite", 1, SR_LO, lambda g, i: whoosh(g, 0.6, 200, 2500, 0.7))
    add("Charge_Burn_Loop", 1, SR_LO, lambda g, i: loop(g, 3.0, lambda g, d: fire_bed(g, d, 300) + hp(g.noise(d), g.sr, 3000) * 0.3, 0.65))
    add("Rocket_Flight_Loop", 1, SR_LO, lambda g, i: loop(g, 2.0, lambda g, d: lp(g.noise(d), g.sr, 2500) + bp(g.noise(d), g.sr, 300, 800) * 0.6, 0.7))
    add("Throw_Fizz_Loop", 1, SR_LO, lambda g, i: loop(g, 2.0, lambda g, d: hp(g.noise(d), g.sr, 4000) * 0.4 + grains(g, d, 60, 0.002, 2000, 8000) * 0.3, 0.3))
    add("Throw_Whoosh", 2, SR_LO, lambda g, i: whoosh(g, 0.35, 400, 3000, 0.55))
    add("Throw_Bounce", 3, SR_LO, lambda g, i: clank(g, g.r(1400, 2200), 0.25, 0.55, 0.4))
    add("Throw_Stick", 1, SR_LO, lambda g, i: finish(seq(g, 0.4, (lp(g.noise(0.08), g.sr, 1000) * env_exp(g.n(0.08), g.sr, 0.015), 0), (modal(g, 0.08, [1700, 2900], [0.015, 0.01]), 0.02)), 0.6, sr=g.sr))
    add("Throw_Land", 2, SR_LO, lambda g, i: knock(g, g.r(250, 400), 0.25, 0.5))

    # ---- traps, alarm, sentry
    add("Trap_Spike", 2, SR_LO, lambda g, i: finish(seq(g, 0.4, (click(g, 0.004, 1500), 0), (impact(g, "Flesh") * 0.6, 0.005)), 0.6, sr=g.sr))
    add("Trap_Snare_Snap", 1, SR_LO, lambda g, i: finish(seq(g, 0.8, (clank(g, 700, 0.6, 1.0, 1.0), 0), (click(g, 0.005, 1000) * 2, 0)), 0.9, sr=g.sr))
    add("Trap_Snare_Set", 1, SR_LO, lambda g, i: finish(seq(g, 0.9, (creak(g, 0.5, 600, 1100, 0.4), 0), (modal(g, 0.1, [1800, 2900], [0.02, 0.015]), 0.55)), 0.6, sr=g.sr))
    add("Trap_Mine_Click", 1, SR_LO, lambda g, i: finish(seq(g, 0.3, (click(g, 0.004, 2000) * 1.5, 0), (beep(g, 3000, 0.08), 0.03)), 0.7, sr=g.sr))
    add("Alarm_Siren_Loop", 1, SR_LO, lambda g, i: finish(siren(g, 2.0), 0.7, sr=g.sr, loop=True))
    add("Event_RaidAlarm", 1, SR_LO, lambda g, i: finish(seq(g, 1.2, *[(beep(g, 1500 if k % 2 == 0 else 1100, 0.14, "square"), 0.16 * k) for k in range(6)]), 0.55, sr=g.sr))
    add("Sentry_Target", 1, SR_LO, lambda g, i: finish(seq(g, 0.5, *[(beep(g, 1800 + 300 * k, 0.05, "square"), 0.08 * k) for k in range(4)]), 0.55, sr=g.sr))

    # ---- abilities
    add("Ability_Vex_Tactical", 1, SR_LO, lambda g, i: finish(seq(g, 0.9, (lp(g.noise(0.1), g.sr, 1200) * env_exp(g.n(0.1), g.sr, 0.02) * 1.3, 0), (sine(g, 0.5, 2500, 600) * env_exp(g.n(0.5), g.sr, 0.15) * 0.3 + bp(g.noise(0.5), g.sr, 2000, 7000) * env_exp(g.n(0.5), g.sr, 0.15) * 0.4, 0.02)), 0.7, sr=g.sr))
    add("Ability_Vex_Ultimate", 1, SR_LO, lambda g, i: finish(seq(g, 1.2, (knock(g, 160, 0.4), 0), (sine(g, 0.7, 120, 480) * env_ad(g.n(0.7), g.sr, 0.5, 0.1) * 0.5, 0.15)), 0.7, sr=g.sr))
    add("Ability_Warden_Tactical", 1, SR_LO, lambda g, i: chime(g, [1400], 0.1, 1.2, 0.6))
    add("Ability_Warden_Ultimate", 1, SR_LO, lambda g, i: finish(rotor(g, 1.2, 180) * np.linspace(0.1, 1, g.n(1.2)), 0.6, sr=g.sr))
    add("Ability_Bulwark_Tactical", 1, SR_LO, lambda g, i: finish(seq(g, 1.0, (sine(g, 0.3, 150, 60) * env_exp(g.n(0.3), g.sr, 0.06), 0), (hiss(g, 0.8, 1500, 7000, 0.05), 0.1)), 0.7, sr=g.sr))
    add("Ability_Bulwark_Ultimate", 1, SR_LO, lambda g, i: finish(sine(g, 1.0, 80, 220) * env_ad(g.n(1.0), g.sr, 0.25, 0.4) + saw(g, 1.0, 110, 330) * env_ad(g.n(1.0), g.sr, 0.25, 0.4) * 0.2, 0.7, sr=g.sr))
    add("Ability_Patch_Tactical", 1, SR_LO, lambda g, i: finish(seq(g, 0.8, (chime(g, [1046, 1318], 0.06, 0.3), 0), (rotor(g, 0.6, 220) * env_ad(g.n(0.6), g.sr, 0.3, 0.2) * 0.6, 0.1)), 0.6, sr=g.sr))
    add("Ability_Patch_Ultimate", 1, SR_LO, lambda g, i: finish(seq(g, 1.0, (knock(g, 220, 0.3), 0), (beep(g, 1200, 0.1), 0.25), (beep(g, 1600, 0.15), 0.4)), 0.6, sr=g.sr))
    add("Ability_Forge_Tactical", 1, SR_LO, lambda g, i: clank(g, 420, 0.8, 0.85, 1.2))
    add("Ability_Forge_Ultimate", 1, SR_LO, lambda g, i: finish(seq(g, 2.0, (clank(g, 220, 1.2, 1.0, 2.0), 0), (lp(g.noise(1.5), g.sr, 300) * env_ad(g.n(1.5), g.sr, 0.02, 0.4) * 1.5, 0)), 0.9, sr=g.sr))
    add("Ability_JumpPad_Loop", 1, SR_LO, lambda g, i: loop(g, 2.0, lambda g, d: sine(g, d, 110) * 0.5 + sine(g, d, 220) * 0.2 + bp(g.noise(d), g.sr, 200, 900) * 0.2, 0.35))
    add("Ability_JumpPad_Launch", 1, SR_LO, lambda g, i: finish(sine(g, 0.5, 150, 900) * env_ad(g.n(0.5), g.sr, 0.01, 0.15) + whoosh(g, 0.5, 300, 3000) * 0.4, 0.7, sr=g.sr))
    add("Ability_Smoke_Loop", 1, SR_LO, lambda g, i: loop(g, 3.0, lambda g, d: bp(g.noise(d), g.sr, 800, 6000), 0.4))
    add("Ability_ShieldWall_Loop", 1, SR_LO, lambda g, i: loop(g, 3.0, lambda g, d: sine(g, d, 90) * 0.5 + sine(g, d, 181) * 0.25 + hp(g.noise(d), g.sr, 6000) * 0.08, 0.4))
    add("Ability_Wall_Slam", 1, SR_LO, lambda g, i: clank(g, 300, 1.0, 0.85, 1.5))
    add("Ability_Break", 1, SR_LO, lambda g, i: finish(grains(g, 0.8, 700, 0.002, 1500, 9000) * env_exp(g.n(0.8), g.sr, 0.2) + sine(g, 0.6, 600, 100) * env_exp(g.n(0.6), g.sr, 0.15) * 0.5, 0.7, sr=g.sr))
    add("Drone_Hover_Loop", 1, SR_LO, lambda g, i: loop(g, 2.0, lambda g, d: rotor(g, d, 180), 0.5))
    add("Drone_Ping", 1, SR_LO, lambda g, i: chime(g, [1760], 0.1, 0.8, 0.5))
    add("Drone_End", 1, SR_LO, lambda g, i: finish(sine(g, 0.8, 900, 120) * env_exp(g.n(0.8), g.sr, 0.3), 0.55, sr=g.sr))

    # ---- world events
    add("Airdrop_Signal_Pop", 1, SR_LO, lambda g, i: finish(seq(g, 1.0, (click(g, 0.006, 600) * 2, 0), (hiss(g, 0.8, 1500, 8000, 0.01), 0.02)), 0.75, sr=g.sr))
    add("Airdrop_Smoke_Loop", 1, SR_LO, lambda g, i: loop(g, 3.0, lambda g, d: bp(g.noise(d), g.sr, 1500, 8000) + grains(g, d, 40, 0.002, 2000, 6000) * 0.3, 0.45))
    add("Airdrop_Crate_Land", 1, SR_LO, lambda g, i: finish(seq(g, 1.5, (lp(g.noise(0.5), g.sr, 300) * env_exp(g.n(0.5), g.sr, 0.1) * 2, 0), (sine(g, 0.4, 80, 40) * env_exp(g.n(0.4), g.sr, 0.1) * 1.5, 0), (clank(g, 500, 0.6, 0.5), 0.02)), 0.9, sr=g.sr))
    add("Airdrop_Chute_Loop", 1, SR_LO, lambda g, i: loop(g, 2.0, lambda g, d: lp(g.noise(d), g.sr, 700) * (0.5 + 0.5 * np.abs(np.sin(2 * np.pi * 3.0 * g.t(d)))), 0.45))
    add("Dropship_Engine_Loop", 1, SR_LO, lambda g, i: loop(g, 4.0, lambda g, d: engine(g, d, 55, 1.0) + sine(g, d, 440) * 0.08 * (1 + np.sin(2 * np.pi * 0.5 * g.t(d))), 0.9, 0.5))
    add("Dropship_Hatch", 1, SR_LO, lambda g, i: finish(seq(g, 1.2, (clank(g, 260, 0.8, 0.8, 1.5), 0), (hiss(g, 0.8, 1000, 6000, 0.02), 0.1)), 0.8, sr=g.sr))
    add("Airship_Engine_Loop", 1, SR_LO, lambda g, i: loop(g, 4.0, lambda g, d: engine(g, d, 38, 0.7) * (0.75 + 0.25 * np.abs(np.sin(2 * np.pi * 4.0 * g.t(d)))), 0.9, 0.5))
    add("Airship_Horn", 1, SR_LO, lambda g, i: horn(g, 3.0))
    add("Airship_Crates_Unlock", 1, SR_LO, lambda g, i: finish(seq(g, 2.0, *[(clank(g, 300, 0.4, 0.6, 1.2), 0.35 * k) for k in range(3)], (chime(g, [784, 988, 1175], 0.1, 0.5), 1.1)), 0.8, sr=g.sr))
    add("Vault_Door_Open", 1, SR_LO, lambda g, i: finish(seq(g, 3.0, (clank(g, 200, 0.8, 0.8, 2.0), 0), (motor(g, 2.0, 90, False) * env_ad(g.n(2.0), g.sr, 0.2, 0.8) * 0.6, 0.3), (clank(g, 180, 1.0, 0.8, 2.0), 2.3)), 0.85, sr=g.sr))
    add("Vault_Door_Close", 1, SR_LO, lambda g, i: finish(seq(g, 2.6, (motor(g, 1.8, 85, False) * env_ad(g.n(1.8), g.sr, 0.2, 0.7) * 0.6, 0), (clank(g, 160, 1.0, 0.9, 2.0), 1.9)), 0.85, sr=g.sr))
    add("Vault_Chip_Accept", 1, SR_LO, lambda g, i: finish(seq(g, 0.8, (beep(g, 1300, 0.07), 0), (beep(g, 1300, 0.07), 0.1), (chime(g, [1568], 0.1, 0.4), 0.25)), 0.55, sr=g.sr))
    add("Event_Announce", 1, SR_LO, lambda g, i: chime(g, [659, 784, 988], 0.16, 0.9, 0.55))

    # ---- UI (2D)
    add("UI_Click", 1, SR_LO, lambda g, i: finish(beep(g, 1800, 0.03) + click(g, 0.002, 3000) * 0.3, 0.35, sr=g.sr))
    add("UI_Hover", 1, SR_LO, lambda g, i: finish(beep(g, 2600, 0.02), 0.15, sr=g.sr))
    add("UI_Keypad", 1, SR_LO, lambda g, i: finish(beep(g, 1336, 0.08) + beep(g, 770, 0.08), 0.35, sr=g.sr))
    add("UI_Hotbar", 1, SR_LO, lambda g, i: finish(click(g, 0.003, 2500) + bp(g.noise(0.05), g.sr, 1500, 5000) * env_exp(g.n(0.05), g.sr, 0.01) * 0.5, 0.3, sr=g.sr))
    add("UI_Inventory_Open", 1, SR_LO, lambda g, i: finish(bp(g.noise(0.25), g.sr, 600, 4000) * env_ad(g.n(0.25), g.sr, 0.05, 0.06), 0.35, sr=g.sr))
    add("UI_Inventory_Close", 1, SR_LO, lambda g, i: finish(bp(g.noise(0.2), g.sr, 500, 3000) * env_ad(g.n(0.2), g.sr, 0.02, 0.05), 0.3, sr=g.sr))
    add("UI_Map_Open", 1, SR_LO, lambda g, i: finish(bp(g.noise(0.35), g.sr, 1500, 8000) * env_ad(g.n(0.35), g.sr, 0.08, 0.08), 0.35, sr=g.sr))
    add("UI_Map_Close", 1, SR_LO, lambda g, i: finish(bp(g.noise(0.25), g.sr, 1500, 7000) * env_ad(g.n(0.25), g.sr, 0.03, 0.06), 0.3, sr=g.sr))
    add("UI_Panel_Open", 1, SR_LO, lambda g, i: finish(seq(g, 0.2, (beep(g, 900, 0.05), 0), (beep(g, 1350, 0.06), 0.05)), 0.3, sr=g.sr))
    add("UI_Panel_Close", 1, SR_LO, lambda g, i: finish(seq(g, 0.2, (beep(g, 1350, 0.05), 0), (beep(g, 900, 0.06), 0.05)), 0.3, sr=g.sr))
    add("UI_Item_Move", 2, SR_LO, lambda g, i: finish(bp(g.noise(0.08), g.sr, 800, 4000) * env_ad(g.n(0.08), g.sr, 0.01, 0.02) + click(g, 0.002, 2000) * 0.3, 0.3, sr=g.sr))
    add("UI_Item_Drop", 1, SR_LO, lambda g, i: finish(whoosh(g, 0.15, 400, 2500), 0.3, sr=g.sr))

    return L


# =====================================================================================
#  Output
# =====================================================================================

def trim_tail(x, sr, floor=0.0006):
    """drop the silent end of one-shots (reverb tails decay below -64 dB), with a short fade"""
    loud = np.nonzero(np.abs(x) > floor)[0]
    if len(loud) == 0:
        return x[: int(0.05 * sr)]
    end = min(len(x), loud[-1] + int(0.02 * sr))
    y = np.array(x[:end], dtype=float)
    f = min(len(y), int(0.02 * sr))
    if f > 0:
        y[-f:] *= np.linspace(1, 0, f)
    return y


def write_wav(path, x, sr):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    data = (np.clip(x, -1, 1) * 32767).astype("<i2").tobytes()
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(sr)
        w.writeframes(data)


def group_of(cue):
    return cue.split("_", 1)[0]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", default="", help="only cues starting with this")
    ap.add_argument("--out", default=OUT)
    ap.add_argument("--synth-guns", action="store_true", help="also write the old synthesized gun sounds")
    args = ap.parse_args()

    cues = cue_list()
    count = 0
    total_bytes = 0
    for index, (cue, variations, sr, fn) in enumerate(cues):
        if args.only and not cue.startswith(args.only):
            continue
        if cue.startswith("Gun_") and not args.synth_guns:
            continue   # guns use real recordings: Tools/Audio/vectra_real_gun_sounds.py
        for v in range(variations):
            # fixed seeds: re-running gives the same files
            g = Gen(seed=(hash_name(cue) * 31 + v) & 0xFFFFFFFF, sr=sr)
            x = np.asarray(fn(g, v), dtype=float)
            if not cue.endswith("_Loop"):
                x = trim_tail(x, sr)
            name = "SW_%s_%02d.wav" % (cue, v + 1)
            path = os.path.join(args.out, group_of(cue), name)
            write_wav(path, x, sr)
            count += 1
            total_bytes += len(x) * 2
    print("wrote %d files (%.1f MB) to %s" % (count, total_bytes / 1e6, args.out))


def hash_name(s):
    h = 2166136261
    for c in s.encode():
        h = ((h ^ c) * 16777619) & 0xFFFFFFFF
    return h


if __name__ == "__main__":
    main()
