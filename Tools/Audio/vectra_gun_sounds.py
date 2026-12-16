"""
Vectra gun sounds: three designed options (A, B, C) for every gun, all synthesized from scratch
(no recordings or samples, CC0 like the rest of Audio/Placeholder).

    python Tools/Audio/vectra_gun_sounds.py --preview <folder>   # writes a listening page with every option
    python Tools/Audio/vectra_make_placeholder_sounds.py          # uses the option picked in PICKS below

How a shot is built (each part is a separate layer so options can differ in a controlled way):
  blast   muzzle blast: a Friedlander pressure pulse (the shape of a real blast wave) plus muzzle turbulence
          noise in the gun's "bark" band, saturated for punch. Length and band follow the calibre.
  sub     low kick: a short falling sine, the chest thump of big calibres.
  crack   supersonic bullets: a tiny N-wave (the sonic boom of the bullet). Rifles have it, SMGs barely.
  mech    the gun's own action: bolt carrier, slide, open bolt, pump, lever, drum ratchet, with metal
          resonances tuned per gun so every gun's mechanics sound different.
  extras  what makes the gun itself: brass tinkle, incendiary hiss, motor whine, steam vent, capacitor
          zap, welding arc, rail ring, cable spool...
  tail    outdoors: ground reflection, slapback echoes off terrain and a two-band diffuse tail
          (lows ring longer than highs). Far layer: highs gone, rolling thunder-like echoes.
"""

import argparse
import math
import os
import subprocess
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vectra_make_placeholder_sounds as B  # noqa: E402  (DSP toolkit)

lp, hp, bp, peak = B.lp, B.hp, B.bp, B.peak
env_exp, env_ad, mix, pad, sine, saw, square = B.env_exp, B.env_ad, B.mix, B.pad, B.sine, B.saw, B.square
grains, finish, Gen = B.grains, B.finish, B.Gen

# The option Jonah picked for each gun ("A", "B" or "C"). Until he picks, A is used.
PICKS = {}

# =====================================================================================
#  building blocks
# =====================================================================================


def sig(x):
    return np.asarray(x, dtype=float).view(B.Sig)


def friedlander(g, tpos, b=1.8, dur=None):
    """blast-wave pressure: instant rise, positive phase of length tpos, then a shallow negative phase"""
    dur = dur or tpos * 12
    t = g.t(dur)
    rise = np.clip(t / 0.00012, 0, 1)
    p = (1 - t / tpos) * np.exp(-b * t / tpos)
    return sig(p * rise)


def sat(x, drive):
    if drive <= 0:
        return x
    return sig(np.tanh(np.asarray(x) * drive) / math.tanh(drive))


def nwave(g, length=0.0003, level=1.0):
    """bullet's sonic boom: a linear ramp from +1 to -1 with sharp edges"""
    n = max(4, int(length * g.sr))
    w = np.linspace(1, -1, n)
    x = np.concatenate([w, np.zeros(int(0.004 * g.sr))])
    return hp(sig(x), g.sr, 900) * level


def metal(g, dur, f, ring=1.0, level=1.0, partials=(1.0, 2.32, 3.86, 5.1, 6.9), bright=0.5):
    """struck metal part: inharmonic partials, higher ones die faster, plus the strike noise"""
    t = g.t(dur)
    out = np.zeros_like(t)
    for k, m in enumerate(partials):
        fk = f * m * g.r(0.985, 1.015)
        if fk > g.sr * 0.45:
            continue
        a = (0.75 ** k) * (0.6 + bright)
        d = ring * 0.06 / (1 + 0.8 * k)
        out += a * np.sin(2 * np.pi * fk * t + g.r(0, 6.28)) * np.exp(-t / d)
    strike = hp(g.noise(0.004), g.sr, 1500) * env_exp(g.n(0.004), g.sr, 0.0008)
    return sig(mix(len(t), (sig(out), 0, g.sr), (strike * 0.8, 0, g.sr))) * level


def thock(g, f=600, dur=0.06, level=1.0):
    """dull plastic/polymer knock"""
    x = metal(g, dur, f, ring=0.25, partials=(1.0, 1.7, 2.9), bright=0.1)
    return lp(x, g.sr, 3000) * level


def friction(g, dur, lo=700, hi=5000, rough=25, level=0.4):
    """metal-on-metal slide: band noise with stick-slip roughness"""
    n = g.n(dur)
    lfo = np.abs(lp(g.noise(dur), g.sr, rough)) * 3
    x = bp(g.noise(dur), g.sr, lo, hi) * sig(lfo) * env_ad(n, g.sr, dur * 0.25, dur * 0.35)
    return x * level


def spring(g, f=2100, dur=0.12, level=0.25):
    """buffer-spring 'boing': a ring with a small falling chirp"""
    x = sine(g, dur, f * 1.12, f) * env_exp(g.n(dur), g.sr, dur / 3)
    x = x + sine(g, dur, f * 2.6, f * 2.4) * env_exp(g.n(dur), g.sr, dur / 6) * 0.3
    return x * level


def brass(g, start=0.38, level=0.12, plastic=False):
    """spent casing bouncing on the ground"""
    parts = []
    t = start
    a = level
    for _ in range(3):
        if plastic:
            parts.append((thock(g, g.r(900, 1300), 0.04, a), t, g.sr))
        else:
            parts.append((metal(g, 0.15, g.r(3800, 5200), ring=0.8, level=a, partials=(1.0, 2.7, 5.4), bright=0.9), t, g.sr))
        t += g.r(0.07, 0.14)
        a *= 0.55
    return mix(g.n(t + 0.2), *parts)


def ratchet(g, count, rate, f=1800, level=0.35, accel=0.0):
    parts = []
    t = 0.0
    r = rate
    for i in range(count):
        parts.append((metal(g, 0.03, f * g.r(0.95, 1.05), ring=0.3, level=level), t, g.sr))
        t += 1.0 / max(r, 1)
        r *= (1 + accel)
    return mix(g.n(t + 0.05), *parts)


def sizzle(g, dur=0.5, level=0.25):
    n = g.n(dur)
    hissy = hp(g.noise(dur), g.sr, 3500) * env_ad(n, g.sr, 0.02, dur * 0.4)
    crack = grains(g, dur, 220, 0.0015, 2500, 9000) * env_exp(n, g.sr, dur * 0.5)
    return (hissy + crack * 1.2) * level


def motor_whine(g, dur, f0, f1, level=0.15):
    t = g.t(dur)
    f = f0 * (f1 / f0) ** (t / dur)
    ph = np.cumsum(f) / g.sr
    x = sum(np.sin(2 * np.pi * k * ph) / k for k in (1, 2, 3, 5))
    return sig(x) * env_ad(g.n(dur), g.sr, 0.01, dur * 0.5) * level


def vent(g, dur=0.35, level=0.35, lo=1500, hi=9000):
    return bp(g.noise(dur), g.sr, lo, hi) * env_ad(g.n(dur), g.sr, 0.004, dur * 0.35) * level


def zap(g, dur, f0, f1, buzz=110, crackle=1.0, level=1.0):
    """capacitor discharge: falling tone, amplitude-buzzed, with ionized crackle"""
    t = g.t(dur)
    f = f0 * (f1 / f0) ** (t / dur)
    ph = np.cumsum(f) / g.sr
    tone = np.sin(2 * np.pi * ph) + 0.5 * np.sign(np.sin(2 * np.pi * ph * 0.5)) * 0.4
    am = 0.55 + 0.45 * np.abs(np.sin(np.pi * buzz * t))
    x = sig(tone * am) * env_exp(g.n(dur), g.sr, dur / 3)
    x = lp(x, g.sr, 9000)
    x = x + grains(g, dur, 1500 * crackle, 0.0008, 2500, 11000) * env_exp(g.n(dur), g.sr, dur / 2.5) * 0.7 * crackle
    snap = hp(g.noise(0.003), g.sr, 2000) * env_exp(g.n(0.003), g.sr, 0.0006) * 2
    return mix(len(x), (x, 0, g.sr), (snap, 0, g.sr)) * level


def arc(g, dur, hum=100, sizz=1.0, level=1.0, shimmer=0.0):
    """welding arc: noise chopped by a rectified mains hum, plus the hum's harmonics and spitting sizzle"""
    t = g.t(dur)
    chop = np.abs(np.sin(np.pi * hum * t)) ** 3
    body = bp(g.noise(dur), g.sr, 800, 9000) * sig(chop)
    harm = sig(sum(np.sin(2 * np.pi * hum * k * t) / k for k in (1, 2, 3, 4, 6))) * 0.35
    spit = grains(g, dur, 600 * sizz, 0.001, 3000, 12000) * 0.8 * sizz
    x = body + lp(harm, g.sr, 2500) + spit
    if shimmer:
        x = x + sig(np.sin(2 * np.pi * (2400 + 600 * np.sin(2 * np.pi * 9 * t)) * t)) * shimmer * 0.25
    return x * env_ad(g.n(dur), g.sr, 0.003, dur * 0.5) * level


def whine(g, dur, f0, f1, level=0.2):
    x = sine(g, dur, f0, f1) + 0.3 * sine(g, dur, f0 * 2, f1 * 2)
    return x * env_ad(g.n(dur), g.sr, dur * 0.85, dur * 0.1) * level


def zing(g, dur=0.6, f0=9000, f1=2500, level=0.2):
    t = g.t(dur)
    trem = 0.6 + 0.4 * np.sin(2 * np.pi * 37 * t)
    return sine(g, dur, f0, f1) * sig(trem) * env_exp(g.n(dur), g.sr, dur / 3) * level


def tube(g, f=170, dur=0.35, level=1.0):
    """closed tube: odd harmonics"""
    x = B.modal(g, dur, [f, f * 3, f * 5, f * 7], [0.09, 0.05, 0.03, 0.02], [1, 0.5, 0.25, 0.12])
    return sig(x) * level


def cable(g, dur=0.7, level=0.3):
    """harpoon cable paying out: ratchet clicks fast then slowing, with rope friction"""
    clicks = ratchet(g, 22, 55, 2600, level, accel=-0.045)
    rub = friction(g, dur, 400, 3000, 40, level * 0.8)
    return mix(g.n(dur + 0.1), (clicks, 0, g.sr), (rub, 0, g.sr))


def rocket(g, dur=1.4, level=0.8):
    t = g.t(dur)
    roar = lp(g.noise(dur), g.sr, 2600) * sig(0.7 + 0.3 * np.abs(lp(g.noise(dur), g.sr, 30)) * 3)
    fade = np.exp(-t / (dur * 0.45))
    darken = lp(roar, g.sr, 900)
    x = roar * sig(fade) * 0.6 + darken * sig(np.clip(t / dur, 0, 1)) * sig(fade) * 0.6
    return x * env_ad(g.n(dur), g.sr, 0.03, dur * 0.6) * level


def rattle(g, dur=0.09, level=0.3):
    parts = [(grains(g, dur, 500, 0.002, 1500, 7000) * 0.8, 0, g.sr)]
    for _ in range(3):
        parts.append((metal(g, 0.06, g.r(1800, 4200), ring=0.4, level=0.5), g.r(0.005, dur), g.sr))
    return mix(g.n(dur + 0.08), *parts) * level


def outdoor_tail(g, x, size=0.5, bright=0.5, wet=0.28, slap=0.3):
    """ground bounce + terrain slapbacks + two-band diffuse tail"""
    sr = g.sr
    ground_d = g.r(0.004, 0.008)
    x = mix(len(x) + g.n(0.01), (x, 0, sr), (lp(x, sr, 3500) * 0.45, ground_d, sr))
    reach = 0.35 + 1.3 * size
    n = len(x) + g.n(reach + 0.5)
    parts = [(x, 0, sr)]
    smear = g.noise(0.02) * env_exp(g.n(0.02), sr, 0.006)
    smear = smear / (np.sqrt(np.sum(smear ** 2)) + 1e-9)
    base = lp(x, sr, 1400 + 2200 * bright)
    for k in range(3 + int(size * 4)):
        d = g.r(0.12, reach)
        e = np.convolve(np.asarray(base), np.asarray(smear))[: len(base)]
        parts.append((sig(e) * slap * math.exp(-d / 1.1) * g.r(0.5, 1.0), d, sr))
    y = mix(n, *parts)
    tl = 0.5 + 1.4 * size
    th = 0.15 + 0.45 * size * (0.5 + bright)
    ir_n = g.n(tl * 1.2)
    ir = lp(g.noise(tl * 1.2), sr, 600) * env_exp(ir_n, sr, tl / 6) * (0.25 + 0.5 * size) + bp(g.noise(tl * 1.2), sr, 600, 9000) * env_exp(ir_n, sr, th / 4)
    ir = np.asarray(ir)
    ir /= np.sqrt(np.sum(ir ** 2)) + 1e-9
    N = 1 << int(math.ceil(math.log2(len(y) + ir_n)))
    rev = np.fft.irfft(np.fft.rfft(np.asarray(y), N) * np.fft.rfft(ir, N), N)[: len(y) + ir_n]
    return sig(pad(np.asarray(y), len(rev)) + wet * rev)


def far_tail(g, x, cutoff=800, size=0.6, thunder=1.0):
    """distance: highs gone, rolling echoes off hills spread over seconds"""
    sr = g.sr
    x = lp(lp(x, sr, cutoff, 2), sr, cutoff * 1.6, 2)
    reach = 1.2 + 2.0 * size
    smear = g.noise(0.08) * env_ad(g.n(0.08), sr, 0.01, 0.025)
    smear = np.asarray(smear) / (np.sqrt(np.sum(np.asarray(smear) ** 2)) + 1e-9)
    base = np.convolve(np.asarray(lp(x, sr, cutoff * 0.7)), smear)[: len(x)]
    parts = [(x, 0, sr)]
    for _ in range(int(6 + 6 * size)):
        d = g.r(0.15, reach)
        parts.append((sig(base) * thunder * 0.55 * math.exp(-d / 1.6) * g.r(0.3, 1.0), d, sr))
    y = mix(len(x) + g.n(reach + 0.3), *parts)
    tl = 1.5 + 1.5 * size
    ir = lp(g.noise(tl), sr, 450) * env_exp(g.n(tl), sr, tl / 4)
    ir = np.asarray(ir) / (np.sqrt(np.sum(np.asarray(ir) ** 2)) + 1e-9)
    N = 1 << int(math.ceil(math.log2(len(y) + len(ir))))
    rev = np.fft.irfft(np.fft.rfft(np.asarray(y), N) * np.fft.rfft(ir, N), N)[: len(y) + len(ir)]
    return sig(pad(np.asarray(y), len(rev)) + 0.5 * rev)


# =====================================================================================
#  the firearm model
# =====================================================================================

def firearm(g, P, far=False, suppressed=False):
    """P: design dict (see GUN_OPTIONS)"""
    sr = g.sr
    cal = P.get("cal", 0.5)
    bright = P.get("bright", 0.5)
    lo, hi = P.get("bark", (400, 5000))
    blast_ms = P.get("blast_ms", 0.6 + 2.6 * cal)
    turb = P.get("turb", 0.004 + 0.02 * cal)
    total = g.n(0.9 + cal)

    blast = friedlander(g, blast_ms / 1000.0)
    blast = lp(blast, sr, 1800 + 7000 * bright) * 2.2
    tn = g.n(turb * 6)
    turbulence = bp(g.noise(turb * 6), sr, lo, hi) * env_ad(tn, sr, 0.0002, turb)
    if P.get("boom_body"):   # shotguns, cannons: long low powder roar
        bd = P["boom_body"]
        turbulence = turbulence + lp(g.noise(bd * 5), sr, 900) * env_ad(g.n(bd * 5), sr, 0.001, bd) * 0.8
    x = blast + turbulence * P.get("turb_level", 1.0)
    x = sat(x, P.get("drive", 2.0))

    sub_f = P.get("sub", 90 - 40 * cal)
    sub_d = P.get("sub_d", 0.03 + 0.11 * cal)
    sub = sine(g, sub_d * 5, sub_f * 2.2, sub_f) * env_exp(g.n(sub_d * 5), sr, sub_d)
    x = mix(total, (x, 0, sr), (sub * P.get("sub_level", 0.15 + 0.75 * cal * cal), 0, sr))

    if suppressed:
        # a suppressor removes most of the blast: what is left is a "pfft", the action and the bullet's crack
        x = lp(x, sr, 1600) * 0.22 + bp(g.noise(0.05), sr, 300, 2500) * env_exp(g.n(0.05), sr, 0.012) * 0.6
        x = mix(total, (x, 0, sr))

    if P.get("crack", 0) > 0:
        x = mix(total, (x, 0, sr), (nwave(g, P.get("crack_len", 0.00028), 1.6 * P["crack"]), 0, sr))

    for ev in P.get("mech", []):
        t, f, lvl, ring = ev
        x = mix(total, (x, 0, sr), (metal(g, 0.25, f, ring=ring, level=lvl * (2.0 if suppressed else 1.0)), t, sr))

    for fn, t, lvl in P.get("extras", []):
        layer = fn(g)
        x = mix(max(total, g.n(t) + len(layer)), (x, 0, sr), (layer * lvl, t, sr))

    if far:
        if suppressed:
            x = lp(x, sr, 500) * 0.6
            return finish(far_tail(g, x, 450, 0.2, 0.5), 0.6, 0.2, sr=sr)
        crack_far = nwave(g, 0.0004, 1.0) if P.get("crack", 0) > 0.3 else None
        y = far_tail(g, x, P.get("far_cut", 600 + 600 * bright), P.get("tail", cal), P.get("thunder", 1.0))
        if crack_far is not None:
            y = mix(len(y), (y, 0, sr), (lp(crack_far, sr, 2500) * 0.35 * P["crack"], 0, sr))
        return finish(y, 0.85, 0.25, sr=sr)

    x = outdoor_tail(g, x, P.get("tail", cal), bright, P.get("wet", 0.28), P.get("slap", 0.3) * (0.4 if suppressed else 1.0))
    return finish(x, 0.98, 0.08, sr=sr)


# =====================================================================================
#  action presets (what happens after the bang)
# =====================================================================================

def ar_action(rof, f, level=0.18, spring_f=None):
    """bolt carrier back, buffer spring, bolt home"""
    ev = [(rof * 0.22, f, level, 0.5), (rof * 0.7, f * 0.82, level * 1.2, 0.7)]
    extras = []
    if spring_f:
        extras.append((lambda g, s=spring_f: spring(g, s, 0.1, 1.0), rof * 0.3, level * 1.1))
    return ev, extras


def pump_action(t=0.42, f=900, level=0.5):
    return [(lambda g: friction(g, 0.12, 600, 4000, 30, 0.9), t, level * 0.7),
            (lambda g: metal(g, 0.2, f, 0.8), t + 0.1, level),
            (lambda g: friction(g, 0.1, 600, 4000, 30, 0.9), t + 0.2, level * 0.6),
            (lambda g: metal(g, 0.25, f * 0.78, 1.0), t + 0.3, level * 1.2)]


def lever_action(t=0.36, f=1300, level=0.45):
    return [(lambda g: metal(g, 0.15, f, 0.5), t, level),
            (lambda g: friction(g, 0.14, 900, 5000, 35, 0.8), t + 0.03, level * 0.5),
            (lambda g: metal(g, 0.2, f * 0.85, 0.7), t + 0.2, level * 1.1),
            (lambda g: brass(g, 0.0, 0.5), t + 0.12, level * 0.6)]


def bolt_action(t=0.55, f=1500, level=0.4):
    return [(lambda g: metal(g, 0.1, f * 1.2, 0.4), t, level * 0.8),
            (lambda g: friction(g, 0.14, 1000, 6000, 30, 0.8), t + 0.06, level * 0.6),
            (lambda g: friction(g, 0.12, 1000, 6000, 30, 0.8), t + 0.26, level * 0.6),
            (lambda g: metal(g, 0.18, f, 0.7), t + 0.38, level),
            (lambda g: metal(g, 0.12, f * 1.3, 0.4), t + 0.45, level * 0.8)]


def X(fn, t, lvl):
    return (fn, t, lvl)


# =====================================================================================
#  the guns and their three options
# =====================================================================================

GUN_INFO = {
    # id: (shown name, type, refire seconds, auto)
    "skitter":          ("Skitter", "Machine pistol (light rounds)", 0.07, True),
    "rivet_9":          ("Rivet-9", "Nail SMG (fires steel nails)", 0.085, True),
    "buzzsaw_45":       ("Buzzsaw-45", "SMG (light rounds)", 0.10, True),
    "scrapper_556":     ("Scrapper 5.56", "Drum assault rifle, scrap-built", 0.15, True),
    "cinder_7":         ("Cinder-7", "Carbine (hits set targets burning)", 0.11, True),
    "valkyrie_m":       ("Valkyrie-M", "Bullpup assault rifle", 0.12, True),
    "apex_47":          ("Apex-47", "Heavy assault rifle", 0.133, True),
    "overclock_lmg":    ("Overclock LMG", "Light machine gun, spins up", 0.10, True),
    "vented_overclock": ("\"Vented\" Overclock LMG", "Legendary light machine gun", 0.085, True),
    "breacher_12":      ("Breacher-12", "Pump shotgun", 1.0, False),
    "shrapnel_8":       ("Shrapnel-8", "Drum shotgun, semi-auto", 0.35, False),
    "slag_hammer":      ("Slag-Hammer", "Slag cannon, break-action (molten shot)", 0.35, False),
    "kinetic_0":        ("Kinetic-0", "Slug cannon (recoil throws you)", 0.9, False),
    "long_line":        ("Long-Line", "Scout rifle, semi-auto", 0.45, False),
    "vulture_308":      ("Vulture-308", "Designated marksman rifle", 0.30, False),
    "deadeye_mk2":      ("Deadeye-MkII", "Lever-action rifle", 0.65, False),
    "rail_spike":       ("Rail-Spike", "Rail rifle (slugs pierce)", 1.4, False),
    "proto_rail_spike": ("\"Prototype\" Rail-Spike", "Legendary rail rifle", 1.1, False),
    "jolt_x":           ("Jolt-X", "Electric SMG", 0.075, True),
    "arc_welder":       ("Arc-Welder", "Arc beam (very fast)", 0.06, True),
    "hyper_arc_welder": ("\"Hyper-Arc\" Welder", "Legendary arc beam", 0.05, True),
    "thumper_gl":       ("Thumper-GL", "Grenade launcher", 0.9, False),
    "harpoon_x":        ("Harpoon-X", "Harpoon gun (yanks targets)", 0.5, False),
    "apex_launcher":    ("Apex-Breacher Launcher", "Rocket launcher (raiding)", 2.0, False),
}


def _options():
    O = {}

    # ---------------- pistols / SMGs
    ev, ex = ar_action(0.07, 2600, 0.12)
    O["skitter"] = [
        ("Snappy", "Tight, bright pop with a quick slide clack. Small gun, fast and light.",
         dict(cal=0.25, crack=0.15, bark=(900, 7000), bright=0.8, drive=2.5, tail=0.3, mech=[(0.012, 3100, 0.2, 0.4), (0.045, 2700, 0.22, 0.5)], extras=[X(lambda g: brass(g, 0, 0.6), 0.35, 0.2)])),
        ("Hornet", "Thin, nasty buzz-crack. Higher pitched, almost a whip, with a ringing frame.",
         dict(cal=0.2, crack=0.3, bark=(1500, 9000), bright=1.0, drive=3.5, tail=0.25, turb=0.003, mech=[(0.01, 4200, 0.25, 0.8)], extras=[X(lambda g: metal(g, 0.2, 5200, 1.2, 1.0), 0.002, 0.08)])),
        ("Scrap pistol", "Chunkier, looser. A rattly home-made frame that clatters after each shot.",
         dict(cal=0.35, crack=0.1, bark=(600, 5000), bright=0.55, drive=2.0, tail=0.35, mech=[(0.015, 1900, 0.25, 0.4)], extras=[X(lambda g: rattle(g, 0.06), 0.01, 0.6)])),
    ]
    O["rivet_9"] = [
        ("Air nailer", "Pneumatic: a sharp hiss-pop of compressed air, piston clack and a nail ping. Not a gunpowder sound.",
         dict(cal=0.15, crack=0.0, bark=(1500, 10000), bright=0.9, drive=1.2, turb=0.012, sub=180, sub_level=0.3, tail=0.2,
              mech=[(0.004, 2800, 0.5, 0.4), (0.04, 2300, 0.3, 0.4)], extras=[X(lambda g: vent(g, 0.09, 1.0, 2500, 11000), 0, 0.7), X(lambda g: metal(g, 0.15, 6400, 0.6, 1.0, (1.0, 2.1, 3.3)), 0.002, 0.25)])),
        ("Rivet gun", "Industrial riveter: heavy hammering thunk with a metallic ring, like a construction tool.",
         dict(cal=0.25, crack=0.0, bark=(500, 4000), bright=0.5, drive=2.5, turb=0.006, sub=120, tail=0.25,
              mech=[(0.0, 1500, 0.8, 0.9), (0.03, 900, 0.4, 0.5)], extras=[X(lambda g: vent(g, 0.06, 1.0, 1500, 6000), 0.005, 0.4)])),
        ("Gas spitter", "Gas-powered: a deeper 'thup' of a gas canister with a squeak of the nail leaving.",
         dict(cal=0.2, crack=0.0, bark=(300, 3000), bright=0.4, drive=1.5, turb=0.015, sub=140, sub_level=0.5, tail=0.25,
              mech=[(0.02, 2000, 0.3, 0.4)], extras=[X(lambda g: whine(g, 0.04, 5000, 3200, 1.0), 0.005, 0.12), X(lambda g: vent(g, 0.15, 1.0, 800, 5000), 0.01, 0.35)])),
    ]
    O["buzzsaw_45"] = [
        ("Heavy .45", "Fat, round thump. Slower and lower than the Skitter, open-bolt clunk.",
         dict(cal=0.4, crack=0.05, bark=(400, 4500), bright=0.45, drive=2.2, tail=0.4, mech=[(0.008, 1500, 0.35, 0.5), (0.05, 1250, 0.3, 0.6)], extras=[X(lambda g: brass(g, 0, 0.6), 0.36, 0.2)])),
        ("Chopper", "Punchy and crisp with a hard mechanical chatter; reads clearly in a spray.",
         dict(cal=0.35, crack=0.12, bark=(700, 6500), bright=0.65, drive=3.0, tail=0.35, mech=[(0.006, 2300, 0.4, 0.4), (0.04, 2000, 0.35, 0.4)])),
        ("Buzz", "Lives up to the name: each shot has a short sawing rasp from the action, very fast and aggressive.",
         dict(cal=0.35, crack=0.08, bark=(600, 6000), bright=0.6, drive=2.6, tail=0.35, mech=[(0.03, 1800, 0.3, 0.4)], extras=[X(lambda g: friction(g, 0.05, 1200, 7000, 120, 1.0), 0.01, 0.6)])),
    ]

    # ---------------- assault rifles
    ev1, ex1 = ar_action(0.15, 1600, 0.2, 2100)
    O["scrapper_556"] = [
        ("Junk rifle", "A 5.56 crack with a loose, rattling drum and frame: it sounds bolted together from scrap.",
         dict(cal=0.55, crack=0.7, bark=(500, 6000), bright=0.55, drive=2.5, tail=0.6, mech=ev1, extras=ex1 + [X(lambda g: rattle(g, 0.1), 0.02, 0.7), X(lambda g: brass(g), 0.4, 1.0)])),
        ("Clanker", "Heavier, slower, with a big metallic clank every shot, like the drum is slamming around.",
         dict(cal=0.6, crack=0.55, bark=(400, 5000), bright=0.45, drive=2.2, tail=0.65, mech=[(0.03, 1100, 0.45, 0.9), (0.1, 900, 0.4, 1.0)], extras=[X(lambda g: brass(g), 0.4, 1.0)])),
        ("Rust-bucket", "Raw and rough: dirty, distorted bark with a grinding drum ratchet.",
         dict(cal=0.55, crack=0.6, bark=(450, 5500), bright=0.5, drive=4.5, tail=0.55, mech=[(0.03, 1400, 0.25, 0.5)], extras=[X(lambda g: ratchet(g, 3, 70, 1700, 1.0), 0.05, 0.25)])),
    ]
    ev2, ex2 = ar_action(0.11, 2000, 0.18, 2400)
    O["cinder_7"] = [
        ("Hot carbine", "Crisp carbine shot with a short incendiary hiss after it, like the round is burning.",
         dict(cal=0.5, crack=0.7, bark=(600, 7000), bright=0.65, drive=2.6, tail=0.55, mech=ev2, extras=ex2 + [X(lambda g: sizzle(g, 0.35, 1.0), 0.01, 0.35)])),
        ("Flare", "A 'fwip' of flame on top of the crack, more fire than gun.",
         dict(cal=0.45, crack=0.6, bark=(500, 6000), bright=0.6, drive=2.2, tail=0.5, mech=ev2, extras=[X(lambda g: lp(g.noise(0.3), g.sr, 2500) * env_ad(g.n(0.3), g.sr, 0.02, 0.08), 0.005, 0.7), X(lambda g: sizzle(g, 0.5, 1.0), 0.03, 0.4)])),
        ("Clean carbine", "Straight, realistic short rifle: sharp crack, tight bolt; no fire effect in the shot.",
         dict(cal=0.5, crack=0.8, bark=(700, 7500), bright=0.7, drive=2.8, tail=0.55, mech=ev2, extras=ex2 + [X(lambda g: brass(g), 0.38, 1.0)])),
    ]
    ev3, ex3 = ar_action(0.12, 2300, 0.3, 2600)
    O["valkyrie_m"] = [
        ("Modern bullpup", "Sharp and precise; the action is right next to your ear so its clicks are louder than other rifles.",
         dict(cal=0.55, crack=0.8, bark=(600, 7500), bright=0.7, drive=2.8, tail=0.6, mech=ev3, extras=ex3 + [X(lambda g: brass(g, 0, 0.6), 0.36, 0.8)])),
        ("Polymer", "Tighter, dryer shot with a plastic-y knock from the stock: compact and clean.",
         dict(cal=0.5, crack=0.75, bark=(700, 7000), bright=0.6, drive=2.4, tail=0.5, mech=[(0.03, 2100, 0.15, 0.4)], extras=[X(lambda g: thock(g, 700, 0.06, 1.0), 0.02, 0.4), X(lambda g: thock(g, 550, 0.06, 1.0), 0.09, 0.35)])),
        ("Tech rifle", "Futuristic: the crack has a faint electronic chirp from the gun's smart system.",
         dict(cal=0.55, crack=0.85, bark=(800, 8000), bright=0.75, drive=2.6, tail=0.6, mech=ev3, extras=[X(lambda g: whine(g, 0.03, 3200, 4200, 1.0) * 0 + sine(g, 0.05, 4800, 2600) * env_exp(g.n(0.05), g.sr, 0.015), 0.004, 0.15)])),
    ]
    ev4, ex4 = ar_action(0.133, 1350, 0.25, 1800)
    O["apex_47"] = [
        ("Heavy rifle", "Big, full-bodied shot with a deep thump: the hardest-hitting rifle sound.",
         dict(cal=0.75, crack=0.85, bark=(400, 6000), bright=0.55, drive=2.8, tail=0.8, mech=ev4, extras=ex4 + [X(lambda g: brass(g), 0.42, 1.0)])),
        ("Thunder", "Even more bass and a long rolling tail: you feel it in your chest.",
         dict(cal=0.9, crack=0.7, bark=(250, 4000), bright=0.4, drive=3.5, sub=45, sub_level=1.3, tail=1.0, mech=[(0.04, 1100, 0.3, 0.9), (0.1, 950, 0.35, 1.0)], extras=[X(lambda g: brass(g), 0.45, 1.0)])),
        ("Industrial", "Punchy and metallic: a ringing steel receiver and a boingy spring after every shot.",
         dict(cal=0.7, crack=0.8, bark=(500, 6500), bright=0.6, drive=3.0, tail=0.6, mech=[(0.02, 1200, 0.5, 1.6)], extras=[X(lambda g: spring(g, 1500, 0.2, 1.0), 0.04, 0.35)])),
    ]
    O["overclock_lmg"] = [
        ("Spin-up gun", "Heavy rifle shot over a whining electric motor: the motor is what spins the gun up.",
         dict(cal=0.7, crack=0.8, bark=(450, 6000), bright=0.5, drive=2.8, tail=0.75, mech=[(0.05, 1300, 0.25, 0.7)], extras=[X(lambda g: motor_whine(g, 0.12, 900, 1000, 1.0), 0, 0.12), X(lambda g: ratchet(g, 2, 40, 2400, 1.0), 0.03, 0.15)])),
        ("Belt-fed", "Classic machine gun: thick shot, belt links rattling and clinking with every round.",
         dict(cal=0.75, crack=0.8, bark=(400, 5500), bright=0.5, drive=3.0, tail=0.8, mech=[(0.04, 1200, 0.3, 0.8), (0.08, 1000, 0.3, 0.8)], extras=[X(lambda g: grains(g, 0.06, 400, 0.002, 2000, 8000), 0.02, 0.25), X(lambda g: brass(g), 0.4, 1.0)])),
        ("Overdrive", "Aggressive and saturated, with an electric buzz under it: the gun sounds like it's redlining.",
         dict(cal=0.7, crack=0.7, bark=(500, 7000), bright=0.6, drive=5.0, tail=0.7, mech=[(0.04, 1500, 0.2, 0.6)], extras=[X(lambda g: lp(square(g, 0.1, 120), g.sr, 2000) * env_exp(g.n(0.1), g.sr, 0.04), 0, 0.2)])),
    ]
    O["vented_overclock"] = [
        ("Vented", "The Overclock with steam vents: a hot hiss of venting gas after each shot, no spin-up whine.",
         dict(cal=0.75, crack=0.85, bark=(450, 6500), bright=0.55, drive=3.0, tail=0.8, mech=[(0.04, 1250, 0.25, 0.7)], extras=[X(lambda g: vent(g, 0.25, 1.0), 0.03, 0.4)])),
        ("Furnace", "Deeper and hotter: a roaring, chuffing gun with a bassy pressure release.",
         dict(cal=0.85, crack=0.7, bark=(300, 5000), bright=0.45, drive=3.5, sub=50, tail=0.9, mech=[(0.04, 1000, 0.3, 0.9)], extras=[X(lambda g: vent(g, 0.3, 1.0, 400, 3000), 0.02, 0.6)])),
        ("Legend", "The most polished: crisp heavy crack, clean mechanics and a bright metallic shimmer in the tail.",
         dict(cal=0.75, crack=0.95, bark=(500, 7500), bright=0.75, drive=2.8, tail=0.85, mech=[(0.03, 1500, 0.2, 0.6)], extras=[X(lambda g: metal(g, 0.6, 2900, 3.0, 1.0, (1.0, 1.5, 2.0, 3.0)), 0.003, 0.05), X(lambda g: vent(g, 0.15, 1.0), 0.04, 0.2)])),
    ]

    # ---------------- shotguns / cannons
    O["breacher_12"] = [
        ("Classic pump", "Big wide boom, then the 'chk-chk' of the pump. The shotgun everyone knows.",
         dict(cal=0.9, crack=0.0, bark=(200, 3500), bright=0.4, drive=3.0, boom_body=0.04, tail=0.9, sub=55, extras=pump_action(0.42, 950, 0.5) + [X(lambda g: brass(g, 0, 0.5, True), 0.55, 1.0)])),
        ("Door kicker", "Shorter, harder slam with less tail and a heavier, slower pump: brutal up close.",
         dict(cal=0.95, crack=0.0, bark=(150, 2800), bright=0.3, drive=4.5, boom_body=0.03, tail=0.6, sub=45, sub_level=1.4, extras=pump_action(0.5, 750, 0.65))),
        ("Junk pump", "Rougher, trashier boom and a squeaky, grinding pump that's barely holding together.",
         dict(cal=0.85, crack=0.0, bark=(250, 4000), bright=0.5, drive=3.5, boom_body=0.05, tail=0.8, extras=pump_action(0.42, 1100, 0.45) + [X(lambda g: rattle(g, 0.12), 0.45, 0.6)])),
    ]
    O["shrapnel_8"] = [
        ("Drum shotgun", "Fast boom with a ratchet click as the drum turns to the next shell.",
         dict(cal=0.8, crack=0.0, bark=(220, 3800), bright=0.45, drive=3.0, boom_body=0.035, tail=0.8, extras=[X(lambda g: ratchet(g, 3, 60, 1500, 1.0), 0.12, 0.35)])),
        ("Auto-shotty", "Snappier and more mechanical: a gas-piston slam after each shot, made for rapid fire.",
         dict(cal=0.75, crack=0.0, bark=(300, 4500), bright=0.5, drive=2.8, boom_body=0.03, tail=0.7, mech=[(0.04, 1100, 0.5, 0.8), (0.12, 900, 0.45, 0.9)])),
        ("Scatter", "Wider and noisier: the boom sprays into a crackly hiss, like a cloud of shrapnel.",
         dict(cal=0.8, crack=0.0, bark=(250, 6000), bright=0.6, drive=3.0, boom_body=0.04, tail=0.8, extras=[X(lambda g: grains(g, 0.25, 600, 0.0015, 2500, 9000) * env_exp(g.n(0.25), g.sr, 0.08), 0.01, 0.5), X(lambda g: ratchet(g, 2, 50, 1400, 1.0), 0.15, 0.3)])),
    ]
    O["slag_hammer"] = [
        ("Molten blast", "Huge wet boom of molten slag, then sizzling and spattering as it cools.",
         dict(cal=1.0, crack=0.0, bark=(150, 2500), bright=0.3, drive=3.5, boom_body=0.06, tail=1.0, sub=40, extras=[X(lambda g: sizzle(g, 0.8, 1.0), 0.03, 0.5), X(lambda g: grains(g, 0.6, 80, 0.006, 500, 3000) * env_exp(g.n(0.6), g.sr, 0.2), 0.05, 0.4)])),
        ("Forge hammer", "Like hitting an anvil with a cannon: a massive slam with a ringing iron clang.",
         dict(cal=0.95, crack=0.0, bark=(200, 3000), bright=0.4, drive=4.0, boom_body=0.04, tail=0.9, sub=42, extras=[X(lambda g: metal(g, 1.0, 420, 4.0, 1.0, (1.0, 2.76, 5.4, 8.9)), 0.0, 0.35), X(lambda g: sizzle(g, 0.4, 1.0), 0.05, 0.2)])),
        ("Pressure gun", "A high-pressure steam cannon: hissing release and a deep 'whoomp' instead of gunpowder.",
         dict(cal=0.9, crack=0.0, bark=(150, 2000), bright=0.25, drive=2.0, boom_body=0.08, tail=0.8, sub=38, sub_level=1.4, extras=[X(lambda g: vent(g, 0.6, 1.0, 1200, 8000), 0.0, 0.7), X(lambda g: grains(g, 0.4, 120, 0.004, 800, 4000), 0.06, 0.3)])),
    ]
    O["kinetic_0"] = [
        ("Slug cannon", "A massive single slug: deep cannon boom with a pressure blast that rolls on and on.",
         dict(cal=1.0, crack=0.5, bark=(150, 3000), bright=0.35, drive=4.0, boom_body=0.05, tail=1.0, sub=36, sub_level=1.6, mech=[(0.25, 800, 0.5, 1.2)])),
        ("Air hammer", "A huge burst of compressed air: a 'WHUMP' and a rushing hiss; more force than fire.",
         dict(cal=0.9, crack=0.0, bark=(100, 1500), bright=0.2, drive=2.5, boom_body=0.09, tail=0.8, sub=34, sub_level=1.8, extras=[X(lambda g: vent(g, 0.7, 1.0, 1500, 9000), 0.01, 0.55)])),
        ("Kinetic", "Sci-fi: a bassy concussive drop with a gravity-like 'woom' sweep down after it.",
         dict(cal=0.9, crack=0.6, bark=(200, 3500), bright=0.4, drive=3.0, boom_body=0.04, tail=0.9, sub=40, extras=[X(lambda g: sine(g, 0.7, 320, 40) * env_ad(g.n(0.7), g.sr, 0.01, 0.25), 0.02, 0.6)])),
    ]

    # ---------------- marksman
    O["long_line"] = [
        ("Scout", "Clean, sharp rifle shot with a long echo across the valley; light and precise.",
         dict(cal=0.6, crack=1.0, bark=(700, 8000), bright=0.75, drive=2.5, tail=0.85, mech=[(0.05, 2200, 0.2, 0.5), (0.12, 1900, 0.2, 0.6)], extras=[X(lambda g: brass(g), 0.4, 1.0)])),
        ("Whip", "An extra loud supersonic crack, like a bullwhip; the shot itself is thinner.",
         dict(cal=0.5, crack=1.4, crack_len=0.00022, bark=(900, 9000), bright=0.85, drive=2.2, tail=0.75, mech=[(0.05, 2500, 0.18, 0.5)])),
        ("Hunter", "Warmer and woodier: a classic hunting rifle with a rolling, deep echo.",
         dict(cal=0.65, crack=0.8, bark=(450, 6000), bright=0.55, drive=2.4, tail=0.95, mech=[(0.06, 1500, 0.2, 0.6)], extras=[X(lambda g: thock(g, 420, 0.08, 1.0), 0.01, 0.3)])),
    ]
    O["vulture_308"] = [
        ("DMR", "Powerful .308 crack with a big boom and long echo; semi-auto action clacks right after.",
         dict(cal=0.8, crack=1.1, bark=(500, 7000), bright=0.65, drive=3.0, tail=1.0, mech=[(0.03, 1700, 0.3, 0.6), (0.08, 1400, 0.3, 0.7)], extras=[X(lambda g: brass(g), 0.45, 1.0)])),
        ("Sniper", "Huge and heavy, more like a sniper rifle: deep sub thump and a very long rolling tail.",
         dict(cal=0.9, crack=1.0, bark=(350, 6000), bright=0.5, drive=3.5, sub=42, sub_level=1.4, tail=1.0, thunder=1.3, mech=[(0.04, 1300, 0.3, 0.9)])),
        ("Vulture", "A screaming crack with a metallic, predatory ring: sharp and threatening.",
         dict(cal=0.75, crack=1.3, bark=(700, 9000), bright=0.85, drive=3.0, tail=0.9, mech=[(0.03, 2000, 0.25, 0.5)], extras=[X(lambda g: metal(g, 0.8, 1900, 3.0, 1.0, (1.0, 2.4, 4.1)), 0.002, 0.06), X(lambda g: zing(g, 0.4, 7000, 3500, 1.0), 0.01, 0.06)])),
    ]
    O["deadeye_mk2"] = [
        ("Frontier", "Old-west lever rifle: a round, booming shot and the iconic lever 'ka-chunk'.",
         dict(cal=0.65, crack=0.7, bark=(400, 6000), bright=0.55, drive=2.5, tail=0.9, extras=lever_action(0.36, 1300, 0.45))),
        ("Slick lever", "Brighter, crisper shot and a fast, clean, oiled lever cycle.",
         dict(cal=0.6, crack=0.9, bark=(600, 8000), bright=0.7, drive=2.6, tail=0.8, extras=lever_action(0.3, 1700, 0.4))),
        ("Heavy lever", "Big-bore: heavy thump, slower lever with a heavy metal clack and casing tinkle.",
         dict(cal=0.8, crack=0.6, bark=(300, 5000), bright=0.45, drive=3.0, sub=48, tail=1.0, extras=lever_action(0.42, 1000, 0.55))),
    ]

    # ---------------- rail
    O["rail_spike"] = [
        ("Railgun", "Electromagnetic: a split-second charge whine, a heavy magnetic slam, a supersonic crack and a long metallic ring.",
         dict(cal=0.85, crack=1.2, bark=(400, 6000), bright=0.7, drive=3.0, tail=1.0, sub=45, extras=[X(lambda g: whine(g, 0.05, 1800, 5200, 1.0), 0.0, 0.2), X(lambda g: metal(g, 1.2, 780, 6.0, 1.0, (1.0, 2.0, 3.01, 4.03)), 0.003, 0.18), X(lambda g: zing(g, 0.9, 9000, 2200, 1.0), 0.01, 0.15)])),
        ("Coil cannon", "Heavier and darker: a deep electric 'THOOM' with crackling discharge and less ring.",
         dict(cal=0.95, crack=0.9, bark=(250, 4000), bright=0.45, drive=3.5, tail=1.0, sub=38, sub_level=1.5, extras=[X(lambda g: zap(g, 0.4, 1200, 200, 90, 1.0, 1.0), 0.0, 0.35), X(lambda g: metal(g, 0.8, 520, 4.0, 1.0, (1.0, 2.0, 3.0)), 0.003, 0.12)])),
        ("Hyper-velocity", "Mostly crack: an ear-splitting snap and a high 'zinggg' as the slug tears the air.",
         dict(cal=0.7, crack=1.6, crack_len=0.0002, bark=(800, 9000), bright=0.9, drive=2.5, tail=0.9, extras=[X(lambda g: zing(g, 1.0, 11000, 3000, 1.0), 0.0, 0.3), X(lambda g: whine(g, 0.04, 3000, 7000, 1.0), 0.0, 0.15)])),
    ]
    O["proto_rail_spike"] = [
        ("Prototype", "The Rail-Spike's big brother: double magnetic slam, brighter ring and a crackling energy tail.",
         dict(cal=0.95, crack=1.3, bark=(400, 7000), bright=0.8, drive=3.2, tail=1.0, sub=40, sub_level=1.3, extras=[X(lambda g: whine(g, 0.06, 2000, 7000, 1.0), 0.0, 0.25), X(lambda g: metal(g, 1.4, 910, 7.0, 1.0, (1.0, 2.0, 3.0, 4.0, 5.0)), 0.003, 0.2), X(lambda g: zap(g, 0.6, 3000, 400, 140, 1.5, 1.0), 0.02, 0.25)])),
        ("Unstable", "Feels dangerous: a warbling overcharge, a violent crack and a fizzing, sputtering discharge.",
         dict(cal=0.9, crack=1.3, bark=(400, 7000), bright=0.75, drive=4.5, tail=1.0, sub=42, extras=[X(lambda g: sine(g, 0.08, 2500, 6000) * sig(0.5 + 0.5 * np.sin(2 * np.pi * 60 * g.t(0.08))) * 0.6, 0.0, 0.3), X(lambda g: arc(g, 0.5, 70, 1.5, 1.0), 0.02, 0.3)])),
        ("Gauss", "Clean and cold: a crystal-clear magnetic 'tchoom' with a pure, musical ringing tail.",
         dict(cal=0.85, crack=1.1, bark=(500, 8000), bright=0.85, drive=2.4, tail=1.0, sub=45, extras=[X(lambda g: metal(g, 2.0, 1240, 10.0, 1.0, (1.0, 2.0, 3.0)), 0.003, 0.15), X(lambda g: zing(g, 1.2, 8000, 4000, 1.0), 0.01, 0.12)])),
    ]

    # ---------------- energy
    E = lambda **k: dict(dict(cal=0.15, crack=0.0, bark=(1500, 9000), bright=0.8, drive=1.5, turb=0.002, sub=160, sub_level=0.2, tail=0.3, blast_ms=0.3, turb_level=0.3), **k)
    O["jolt_x"] = [
        ("Zapper", "Capacitor zaps: a sharp electric snap with a quick falling 'pew' and crackle.",
         E(extras=[X(lambda g: zap(g, 0.12, 2200, 600, 120, 1.0, 1.0), 0, 0.9)])),
        ("Tazer", "Rough and buzzing like a stun gun: lower, more crackle and a 60-cycle hum.",
         E(extras=[X(lambda g: zap(g, 0.13, 900, 400, 60, 2.0, 1.0), 0, 0.9)], bright=0.6)),
        ("Pulse", "Cleaner sci-fi blaster: a punchy chirp with a small low thump, very readable in a spray.",
         E(sub=110, sub_level=0.6, extras=[X(lambda g: sine(g, 0.09, 3200, 500) * env_exp(g.n(0.09), g.sr, 0.03), 0, 0.8), X(lambda g: zap(g, 0.08, 1500, 700, 200, 0.5, 1.0), 0, 0.4)])),
    ]
    O["arc_welder"] = [
        ("Welding arc", "A real welder's arc: crackling, spitting buzz with a mains hum. Continuous when you hold fire.",
         E(extras=[X(lambda g: arc(g, 0.09, 100, 1.0, 1.0), 0, 1.0)])),
        ("Tesla", "Lightning: sharp branching snaps and crackles, brighter and more violent.",
         E(extras=[X(lambda g: zap(g, 0.07, 4000, 1500, 300, 2.5, 1.0), 0, 0.8), X(lambda g: arc(g, 0.06, 150, 2.0, 1.0), 0, 0.4)])),
        ("Plasma torch", "A roaring torch: a softer hiss-roar with a low hum, like a jet of plasma.",
         E(extras=[X(lambda g: lp(g.noise(0.1), g.sr, 3500) * env_ad(g.n(0.1), g.sr, 0.005, 0.04), 0, 0.9), X(lambda g: arc(g, 0.09, 80, 0.4, 1.0), 0, 0.5)])),
    ]
    O["hyper_arc_welder"] = [
        ("Hyper-Arc", "The Arc-Welder supercharged: same crackling arc plus a high, shimmering energy whine.",
         E(extras=[X(lambda g: arc(g, 0.08, 120, 1.3, 1.0, shimmer=1.0), 0, 1.0)])),
        ("Storm", "Thunder in a can: a deeper, heavier arc with sharp lightning cracks on top.",
         E(sub=90, sub_level=0.6, extras=[X(lambda g: arc(g, 0.08, 80, 1.5, 1.0), 0, 0.8), X(lambda g: zap(g, 0.05, 5000, 2000, 400, 2.0, 1.0), 0, 0.5)])),
        ("Overcharged", "Unstable and wild: a warbling, distorted arc that sounds like it might blow.",
         E(drive=4.0, extras=[X(lambda g: sat(arc(g, 0.09, 140, 2.0, 1.0, shimmer=0.6), 3.0), 0, 0.8)])),
    ]

    # ---------------- launchers
    O["thumper_gl"] = [
        ("Thoonk", "The classic hollow 'thoonk' of a grenade launcher tube and a revolving-cylinder click.",
         dict(cal=0.4, crack=0.0, bark=(150, 1500), bright=0.2, drive=1.5, boom_body=0.02, tail=0.5, sub=70, extras=[X(lambda g: tube(g, 175, 0.4, 1.0), 0, 0.9), X(lambda g: ratchet(g, 2, 25, 1300, 1.0), 0.3, 0.35)])),
        ("Mortar pop", "Deeper, rounder pop like a mortar tube, with a little whistle as the round leaves.",
         dict(cal=0.5, crack=0.0, bark=(100, 1200), bright=0.2, drive=1.8, boom_body=0.03, tail=0.6, sub=55, extras=[X(lambda g: tube(g, 120, 0.5, 1.0), 0, 1.0), X(lambda g: whine(g, 0.25, 1800, 1200, 1.0) * 0 + sine(g, 0.3, 2200, 1500) * env_ad(g.n(0.3), g.sr, 0.05, 0.1), 0.03, 0.12)])),
        ("Pneumatic", "Air-launched: a sharp hiss-thump and a clanky reload cylinder; lighter and mechanical.",
         dict(cal=0.35, crack=0.0, bark=(300, 3000), bright=0.35, drive=1.5, boom_body=0.015, tail=0.4, sub=90, extras=[X(lambda g: vent(g, 0.2, 1.0, 1000, 7000), 0, 0.6), X(lambda g: tube(g, 230, 0.3, 1.0), 0, 0.6), X(lambda g: metal(g, 0.2, 1200, 0.8), 0.32, 0.4)])),
    ]
    O["harpoon_x"] = [
        ("Harpoon", "A pneumatic punch, the bolt's twang, then the cable whirring out behind it.",
         dict(cal=0.4, crack=0.0, bark=(300, 3000), bright=0.4, drive=1.8, boom_body=0.02, tail=0.45, sub=80, extras=[X(lambda g: B.modal(g, 0.8, [115, 231, 348, 467], [0.25, 0.2, 0.12, 0.08], [1, 0.6, 0.4, 0.2]), 0, 0.5), X(lambda g: cable(g, 0.7, 1.0), 0.04, 0.5)])),
        ("Spear gun", "Thinner and twangier like a speargun's rubber bands snapping, plus a zipping line.",
         dict(cal=0.25, crack=0.0, bark=(500, 4000), bright=0.5, drive=1.2, tail=0.35, sub=120, sub_level=0.3, extras=[X(lambda g: B.modal(g, 0.5, [180, 362, 545], [0.12, 0.08, 0.05]), 0, 0.7), X(lambda g: friction(g, 0.5, 1500, 7000, 60, 1.0), 0.03, 0.4)])),
        ("Whaler", "Heavy-duty: a big gas-powered 'BOOM', a steel cable screaming off a winch, then a clunk.",
         dict(cal=0.6, crack=0.0, bark=(200, 2500), bright=0.35, drive=2.5, boom_body=0.04, tail=0.6, sub=55, extras=[X(lambda g: cable(g, 0.9, 1.0), 0.03, 0.6), X(lambda g: whine(g, 0.6, 1500, 600, 1.0) * 0 + sine(g, 0.6, 1400, 600) * env_ad(g.n(0.6), g.sr, 0.05, 0.25), 0.03, 0.12), X(lambda g: metal(g, 0.3, 650, 1.0), 0.75, 0.4)])),
    ]
    O["apex_launcher"] = [
        ("Rocket", "Ignition pop and a roaring rocket motor that fades as the rocket flies away.",
         dict(cal=0.6, crack=0.0, bark=(200, 3000), bright=0.4, drive=2.5, boom_body=0.03, tail=0.8, sub=50, extras=[X(lambda g: rocket(g, 1.5, 1.0), 0.02, 0.9)])),
        ("Recoilless", "A huge back-blast 'BWOOMP' like a recoilless rifle, with less motor roar.",
         dict(cal=0.95, crack=0.0, bark=(150, 2500), bright=0.3, drive=3.5, boom_body=0.06, tail=1.0, sub=40, sub_level=1.5, extras=[X(lambda g: rocket(g, 0.8, 1.0), 0.03, 0.4)])),
        ("Missile", "A hissing launch and a high-pitched motor scream: more sci-fi missile than bazooka.",
         dict(cal=0.4, crack=0.0, bark=(400, 5000), bright=0.6, drive=2.0, boom_body=0.02, tail=0.7, sub=70, extras=[X(lambda g: vent(g, 0.3, 1.0, 1500, 9000), 0, 0.6), X(lambda g: rocket(g, 1.3, 1.0), 0.05, 0.6), X(lambda g: sine(g, 1.2, 2600, 1500) * env_ad(g.n(1.2), g.sr, 0.1, 0.4), 0.05, 0.08)])),
    ]
    return O


GUN_OPTIONS = _options()
DEFAULT_GUN = "valkyrie_m"   # Gun_Default_* (any gun without its own sounds) uses this gun's picked option


def design(gun, option=None):
    gun = DEFAULT_GUN if gun == "Default" else gun
    opts = GUN_OPTIONS[gun]
    letter = option or PICKS.get(gun, "A")
    return opts["ABC".index(letter)][2]


def gun_fire(g, gun, far=False, suppressed=False, option=None):
    return firearm(g, design(gun, option), far=far, suppressed=suppressed)


# =====================================================================================
#  listening page
# =====================================================================================

def demo(gun, letter, far=False):
    """a short demo: a burst for automatics, a few shots for the rest"""
    name, kind, refire, auto = GUN_INFO[gun]
    shots = 6 if auto else (3 if refire < 0.6 else 2)
    gap = refire if auto else max(refire + 0.35, 0.7 if refire < 0.6 else 1.3)
    if gun == "overclock_lmg":
        shots = 8
    sr = B.SR_HI if not far else B.SR_FAR
    parts = []
    for i in range(shots):
        g = Gen(seed=B.hash_name("%s%s%d%d" % (gun, letter, i, far)), sr=sr)
        parts.append((gun_fire(g, gun, far=far, option=letter), i * gap, sr))
    longest = max(len(p[0]) for p in parts)
    x = mix(int((shots - 1) * gap * sr) + longest, *parts)
    x = np.asarray(x)
    return x / (np.max(np.abs(x)) + 1e-9) * (0.9 if not far else 0.6), sr


def preview(folder):
    os.makedirs(os.path.join(folder, "audio"), exist_ok=True)
    rows = []
    for gun, (name, kind, refire, auto) in GUN_INFO.items():
        opts = []
        for i, (title, desc, _) in enumerate(GUN_OPTIONS[gun]):
            letter = "ABC"[i]
            files = {}
            for far in (False, True):
                x, sr = demo(gun, letter, far)
                base = "%s_%s%s" % (gun, letter, "_far" if far else "")
                wav = os.path.join(folder, "audio", base + ".wav")
                B.write_wav(wav, x, sr)
                mp3 = os.path.join(folder, "audio", base + ".mp3")
                subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", wav, "-codec:a", "libmp3lame", "-q:a", "4", mp3], check=True)
                os.remove(wav)
                files[far] = "audio/" + base + ".mp3"
            opts.append((letter, title, desc, files))
        rows.append((gun, name, kind, auto, opts))
        print("  " + name)
    return rows


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview", required=True, help="folder for the mp3 demos")
    args = ap.parse_args()
    rows = preview(args.preview)
    import json
    with open(os.path.join(args.preview, "guns.json"), "w") as f:
        json.dump([{"id": r[0], "name": r[1], "type": r[2], "auto": r[3],
                    "options": [{"letter": o[0], "title": o[1], "desc": o[2], "near": o[3][False], "far": o[3][True]} for o in r[4]]} for r in rows], f, indent=1)
