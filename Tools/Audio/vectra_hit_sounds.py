"""
Hit feedback sounds (what the shooter hears): hit, headshot, shield break, downed, kill.
Soft and rounded on purpose (no sharp clicks): real CC0 recordings from Freesound (see
Tools/Audio/freesound_sources.json), low-passed, with a slow 4 ms attack. Three options each.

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


def soften(x, fc=4500, attack=0.004, length=None):
    x = lp(hp(x, 180), fc, 2)
    if length:
        x = x[: int(length * SR)]
        f = min(len(x), int(0.06 * SR)); x[-f:] *= np.linspace(1, 0, f) ** 2
    a = min(len(x), int(attack * SR)); x[:a] *= np.linspace(0, 1, a)
    return x


OPTIONS = {
    "Hit": [
        ("Can tap", "A fingertip tapping a metal spray can: a small hollow 'tok'.", lambda: soften(cut("739934", 0.71, 0.25), 5000, length=0.2)),
        ("Ceramic tap", "A finger tapping a big ceramic plate: rounder and warmer.", lambda: soften(cut("634154", 5.0, 0.3), 4500, length=0.22)),
        ("Wood tock", "A wooden desk knock, pitched up: a dull, woody 'tock'.", lambda: soften(pitch(cut("485238", 0.05, 0.4), 1.8), 4000, length=0.18)),
    ],
    "Headshot": [
        ("Soft ding", "A crystal wine glass struck with a rubber mallet, cut short: a clear but soft 'ding'.", lambda: soften(cut("252208", 2.08, 0.5), 6000, length=0.4)),
        ("Bowl tap", "A ceramic bowl tap: a gentle ringing 'tink'.", lambda: soften(cut("848463", 6.26, 0.5), 5500, length=0.4)),
        ("Tok + ding", "The can tap with a quiet glass ding on top: you hear both the hit and the headshot.", lambda: layer(0.45, (soften(cut("739934", 0.71, 0.25), 5000, length=0.2), 0, 1.0), (soften(cut("252208", 2.08, 0.5), 6000, length=0.45), 0.01, 0.6))),
    ],
    "ShieldBreak": [
        ("Glass burst", "A drinking glass breaking, softened: a muffled crunch-and-sparkle.", lambda: soften(cut("848312", 0.40, 0.8), 5000, length=0.7)),
        ("Crunch", "Glass crushed under a boot: a lower, grittier crunch.", lambda: soften(cut("208696", 2.55, 0.7), 4500, length=0.6)),
        ("Pop and shimmer", "A quick ceramic 'pop' then a soft glassy shimmer as the shield falls apart.", lambda: layer(0.8, (soften(cut("634154", 2.0, 0.3), 4000, length=0.2), 0, 0.9), (soften(cut("848312", 0.40, 0.8), 6000, length=0.7), 0.04, 0.6))),
    ],
    "Downed": [
        ("Pillow thump", "A heavy pillow hit: a deep, soft 'thump'.", lambda: soften(cut("388035", 0.29, 0.5), 3000, length=0.45)),
        ("Double knock", "Two low wooden knocks, like knocking on a door: clear but soft.", lambda: layer(0.45, (soften(pitch(cut("485238", 0.05, 0.4), 1.3), 3500, length=0.2), 0, 1.0), (soften(pitch(cut("485238", 0.05, 0.4), 1.15), 3500, length=0.25), 0.13, 0.9))),
        ("Thud + tap", "A blanket thump with a low ceramic tap on top.", lambda: layer(0.5, (soften(cut("575308", 37.48, 0.5), 2500, length=0.45), 0, 1.0), (soften(pitch(cut("634154", 5.0, 0.3), 0.8), 3500, length=0.25), 0, 0.7))),
    ],
    "Kill": [
        ("Glass ring", "The wine glass ringing out longer: a soft, satisfying chime.", lambda: soften(cut("252208", 2.08, 1.2), 6000, length=1.0)),
        ("Small bell", "A small funicular bell, muffled: a warm 'ding'.", lambda: soften(cut("434152", 4.47, 1.0), 4000, length=0.8)),
        ("Bell + tock", "A ceramic diner bell with a wooden tock under it.", lambda: layer(0.7, (soften(cut("189784", 0.39, 0.5), 4500, length=0.4), 0, 0.9), (soften(pitch(cut("485238", 0.05, 0.4), 1.6), 4000, length=0.18), 0, 0.7))),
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
            demo = layer(0, (x, 0, 1.0), (x, 0.7, 1.0), (x, 1.4, 1.0))   # played three times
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
