"""
Hit feedback sounds (what the shooter hears): hit, headshot, shield break, downed (knock), kill.
Round 2 (2026-12-16): Jonah rejected the first set and banned bell, chime, glass and ding sounds.
These follow the feel of his Apex + Rust reference clips: a dry fleshy thwack for hits, a crunch
for headshots, an electric burst for shield breaks, a sub-bass punch with a falling sweep for a
knock, and a heavy boom for a kill. All built from real CC0 recordings on Freesound (see
Tools/Audio/freesound_sources.json); nothing is taken from either game. Three options each.

    python Tools/Audio/vectra_hit_sounds.py --preview DIR   # mp3s + options.json for the listening page
    python Tools/Audio/vectra_hit_sounds.py                 # writes the picked options (PICKS) as WAVs
"""
import argparse, json, os, subprocess, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import vectra_real_gun_sounds as R  # noqa: E402
cut, pitch, lp, hp, layer, norm, SR = R.cut, R.pitch, R.lp, R.hp, R.layer, R.norm, R.SR

PICKS = {"Hit": "A", "Headshot": "A", "ShieldBreak": "A", "Downed": "A", "Kill": "A"}
OUT = os.path.join(R.ROOT, "Audio", "Placeholder", "Hit")


def shape(x, lo=60, hi=7000, attack=0.0015, length=None):
    """Band-limit, trim to length with a soft fade, and round the first few ms."""
    x = lp(hp(x, lo), hi, 2)
    if length:
        x = x[: int(length * SR)]
    f = min(len(x), int(min(0.06, 0.4 * len(x) / SR) * SR)); x[-f:] *= np.linspace(1, 0, f) ** 2
    a = min(len(x), int(attack * SR)); x[:a] *= np.linspace(0, 1, a)
    return x


def sweep(x, r0, r1):
    """Play x with the speed gliding from r0 to r1 (a falling pitch when r1 < r0)."""
    n = len(x); rates = np.linspace(r0, r1, n); pos = np.cumsum(rates)
    pos = pos[pos < n - 1]
    return np.interp(pos, np.arange(n), x)


# building blocks (source id, onset seconds)
def thwack():  return shape(cut("629977", 0.08, 0.3), 90, 6000, length=0.16)        # clothed body hit
def rucksack(): return shape(cut("868718", 0.02, 0.11), 70, 6500, length=0.11)      # rucksack thud
def glove():   return shape(cut("637251", 1.70, 0.3), 80, 5500, length=0.18)        # boxing glove on shoulder
def punch():   return shape(cut("266823", 0.35, 0.4), 60, 6000, length=0.25)        # punch
def soft_imp(): return shape(cut("841274", 0.01, 0.3), 60, 6000, length=0.22)       # soft impact
def tick():    return shape(hp(cut("512471", 0.01, 0.05), 2500), 2500, 9000, attack=0.0008, length=0.03)  # tiny zap tick
def crunch_v(): return shape(cut("680329", 0.02, 0.3), 200, 7500, length=0.22)      # velcro bone crunch
def crunch_c(): return shape(cut("392883", 0.01, 0.35), 200, 7500, length=0.25)     # hard candy crunch
def crunch_e(): return shape(cut("355052", 0.14, 0.3), 200, 7500, length=0.2)       # eggshell crunch
def zap():     return shape(cut("136542", 0.0, 0.25), 150, 8000, length=0.22)       # electric zap
def stun():    return shape(cut("264779", 0.12, 0.3), 150, 8000, length=0.25)       # stun gun crackle
def lowthud(): return shape(cut("879272", 0.0, 0.5), 30, 3000, length=0.45)         # low dull thump
def moog():    return shape(cut("475005", 0.02, 0.9), 30, 4000, length=0.7)         # bass drop impact
def subdrop(): return shape(cut("428073", 0.13, 1.0), 25, 2500, length=0.8)         # smooth sub drop
def rumble():  return shape(cut("856174", 0.42, 1.4), 25, 2000, length=1.1)         # deep sub boom
def pillow():  return shape(cut("482267", 1.78, 0.5), 50, 4000, length=0.4)         # heavy pillow impact
def whoosh():  return shape(cut("568834", 0.44, 0.6), 150, 6000, attack=0.02, length=0.5)
def mitt():    return shape(cut("545523", 0.43, 0.4), 60, 6000, length=0.25)        # boxing mitt whack


OPTIONS = {
    "Hit": [
        ("Thwack + tick", "A dry clothed-body thwack with a tiny electric tick on top, like Apex's hit marker crossed with Rust's.", lambda: layer(0.2, (thwack(), 0, 1.0), (tick(), 0.002, 0.25))),
        ("Rucksack thud", "A short, dull thud from a stuffed rucksack: closest to Rust's fleshy hit.", lambda: layer(0.15, (rucksack(), 0, 1.0), (tick(), 0.0, 0.12))),
        ("Glove pop", "A boxing glove on a shoulder, pitched up a little: rounder and punchier.", lambda: layer(0.2, (pitch(glove(), 1.25), 0, 1.0), (tick(), 0.002, 0.2))),
    ],
    "Headshot": [
        ("Thwack + crunch", "The body thwack with a short bone crunch on top: you hear the hit and the head.", lambda: layer(0.3, (thwack(), 0, 0.9), (crunch_v(), 0.004, 0.75), (tick(), 0, 0.3))),
        ("Hard crunch", "A hard candy crunch over a low thud: crisper and heavier.", lambda: layer(0.3, (crunch_c(), 0, 0.85), (pitch(rucksack(), 0.85), 0, 0.8))),
        ("Crack + zap", "A crunchy crack with a quick electric snap, more Apex-like.", lambda: layer(0.3, (crunch_e(), 0, 0.8), (pitch(zap(), 1.2)[: int(0.12 * SR)], 0.003, 0.45), (thwack(), 0, 0.6))),
    ],
    "ShieldBreak": [
        ("Electric burst", "A stun-gun crackle bursting over a punch: the shield shorting out.", lambda: layer(0.4, (stun(), 0, 0.8), (punch(), 0, 0.7))),
        ("Zap crunch", "An electric zap with a crunch through it: more texture, still no glass.", lambda: layer(0.4, (zap(), 0, 0.75), (crunch_c(), 0.01, 0.55), (lowthud()[: int(0.25 * SR)], 0, 0.6))),
        ("Falling zap", "A zap that drops in pitch as the shield dies, over a soft impact.", lambda: layer(0.45, (sweep(zap(), 1.3, 0.7), 0, 0.8), (soft_imp(), 0, 0.8))),
    ],
    "Downed": [
        ("Sub punch + sweep", "A heavy punch with a sub-bass drop and a falling whoosh: Apex's knock feel, minus the chime.", lambda: layer(0.8, (punch(), 0, 0.9), (subdrop(), 0, 0.8), (sweep(whoosh(), 1.1, 0.6), 0.02, 0.35))),
        ("Pillow slam", "A big pillow slam with a low thump under it: deep and soft, Rust-like.", lambda: layer(0.6, (pillow(), 0, 1.0), (lowthud(), 0, 0.8))),
        ("Double hit", "Two quick heavy body hits, the second lower, with a bass drop.", lambda: layer(0.7, (mitt(), 0, 0.9), (pitch(mitt(), 0.8), 0.1, 0.8), (moog(), 0.1, 0.6))),
    ],
    "Kill": [
        ("Deep boom", "A heavy punch into a deep sub boom with a falling electric fizzle: big and final.", lambda: layer(1.2, (punch(), 0, 0.9), (rumble(), 0, 0.9), (sweep(stun(), 1.0, 0.55), 0.03, 0.3))),
        ("Bass drop", "A synth bass-drop impact with a thwack on top: punchy and short.", lambda: layer(0.9, (thwack(), 0, 0.9), (moog(), 0, 0.9))),
        ("Crunch + boom", "A bone crunch, a low thud and a slow falling whoosh: grittier.", lambda: layer(1.0, (crunch_v(), 0, 0.7), (lowthud(), 0, 0.9), (subdrop(), 0.02, 0.6), (sweep(whoosh(), 1.0, 0.5), 0.03, 0.3))),
    ],
}


def build():
    os.makedirs(OUT, exist_ok=True)
    for name, letter in PICKS.items():
        x = OPTIONS[name]["ABC".index(letter)][2]()
        R.B.write_wav(os.path.join(OUT, "SW_Hit_%s_01.wav" % name), norm(R.resample(x, 32000), 0.7), 32000)


def preview(folder):
    os.makedirs(os.path.join(folder, "audio"), exist_ok=True)
    rows = []
    for name, opts in OPTIONS.items():
        o = []
        for i, (title, desc, fn) in enumerate(opts):
            base = "%s_%s" % (name, "ABC"[i]); wav = os.path.join(folder, "audio", base + ".wav")
            x = norm(fn(), 0.8)
            gap = max(0.7, len(x) / SR + 0.3)
            demo = layer(0, (x, 0, 1.0), (x, gap, 1.0), (x, 2 * gap, 1.0))   # played three times
            R.B.write_wav(wav, demo, SR)
            subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", wav, "-codec:a", "libmp3lame", "-q:a", "4", os.path.join(folder, "audio", base + ".mp3")], check=True)
            os.remove(wav)
            o.append(dict(letter="ABC"[i], title=title, desc=desc, near="audio/%s.mp3" % base))
        rows.append(dict(id=name, options=o))
    json.dump(rows, open(os.path.join(folder, "options.json"), "w"), indent=1)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("--preview", default=""); a = ap.parse_args()
    if a.preview: preview(a.preview)
    else: build()
