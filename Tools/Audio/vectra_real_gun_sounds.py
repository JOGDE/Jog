"""
Vectra gun sounds from real recordings.

Every source is a CC0 (public domain) recording from Freesound, listed with author and link in
Tools/Audio/freesound_sources.json and Audio/Placeholder/LICENSE.md. Nothing comes from other games.

    python Tools/Audio/vectra_real_gun_sounds.py               # writes Audio/Placeholder/Gun/SW_Gun_*.wav
    python Tools/Audio/vectra_real_gun_sounds.py --preview DIR  # also writes mp3 demos for a listening page

Sources are cached in Audio/Sources/Freesound/<id>.mp3 (downloaded on first run from Freesound's CDN).
Each gun cue is cut from those recordings: real shots trimmed at the onset, pitched a little to give each
gun its own size, filtered, layered with a real mechanical/foley or effect layer where the gun needs it
(pump, lever, sizzle, spark, vent), and given a natural fade. Far layers come from real distant recordings.
"""

import argparse
import json
import math
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
CACHE = os.path.join(ROOT, "Audio", "Sources", "Freesound")
OUT = os.path.join(ROOT, "Audio", "Placeholder", "Gun")
SOURCES = json.load(open(os.path.join(HERE, "freesound_sources.json")))
SR = 44100
SR_FAR = 22050
SR_MECH = 32000

sys.path.insert(0, HERE)
import vectra_make_placeholder_sounds as B  # noqa: E402  (filters, wav writer)

# ------------------------------------------------------------------ audio helpers

_cache = {}


def src(sid):
    if sid in _cache:
        return _cache[sid]
    os.makedirs(CACHE, exist_ok=True)
    path = os.path.join(CACHE, "%s.mp3" % sid)
    if not os.path.exists(path):
        subprocess.run(["curl", "-s", "-m", "120", "-A", "Mozilla/5.0", "-o", path, SOURCES[sid]["preview"]], check=True)
    raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", path, "-f", "s16le", "-ac", "1", "-ar", str(SR), "-"],
                         capture_output=True, check=True).stdout
    x = np.frombuffer(raw, "<i2").astype(float) / 32767
    _cache[sid] = x
    return x


def lp(x, fc, order=2):
    return np.asarray(B.lp(x, SR, fc, order))


def hp(x, fc, order=2):
    return np.asarray(B.hp(x, SR, fc, order))


def shelf_low(x, fc, gain_db):
    """low shelf: add a low-passed copy"""
    g = 10 ** (gain_db / 20) - 1
    return x + g * lp(x, fc)


def pitch(x, ratio):
    """resample: ratio > 1 = higher and shorter (smaller gun), < 1 = deeper and longer"""
    if abs(ratio - 1) < 1e-4:
        return x
    n = int(len(x) / ratio)
    return np.interp(np.arange(n) * ratio, np.arange(len(x)), x)


def onset(x, t, search=0.15):
    """refine a rough shot time to the real attack: first sample above 30% of the local peak"""
    a = max(0, int((t - 0.02) * SR))
    b = min(len(x), a + int(search * SR))
    seg = np.abs(x[a:b])
    if len(seg) == 0:
        return a
    thr = seg.max() * 0.3
    i = int(np.argmax(seg > thr))
    return a + i


def cut(sid, t, dur, pre=0.002, fade=None, exact=False):
    x = src(sid)
    o = int(t * SR) if exact else onset(x, t)
    a = max(0, o - int(pre * SR))
    y = x[a : a + int(dur * SR)].copy()
    if len(y) == 0:
        raise ValueError("empty cut %s %.2f" % (sid, t))
    fi = min(len(y), int(0.0015 * SR))
    y[:fi] *= np.linspace(0, 1, fi)
    fade = fade if fade is not None else min(0.35 * dur, 0.4)
    fo = min(len(y), int(fade * SR))
    if fo > 0:
        y[-fo:] *= np.linspace(1, 0, fo) ** 2
    return y


def layer(total, *parts):
    """parts: (signal, start_seconds, gain)"""
    n = max([int(s * SR) + len(x) for x, s, g in parts] + [int(total * SR)])
    out = np.zeros(n)
    for x, s, g in parts:
        i = int(s * SR)
        out[i : i + len(x)] += x * g
    return out


def norm(x, level=0.97):
    x = x - np.mean(x)
    return x / (np.max(np.abs(x)) + 1e-9) * level


def resample(x, sr):
    if sr == SR:
        return x
    n = int(len(x) * sr / SR)
    return np.interp(np.arange(n) * SR / sr, np.arange(len(x)), lp(x, sr * 0.45, 4))


def soft(x, drive=1.5):
    """gentle saturation: more density for heavy guns"""
    return np.tanh(x * drive) / math.tanh(drive)


def room(x, tail=0.6, wet=0.12, fc=3000, seed=1):
    rng = np.random.default_rng(seed)
    n = int(tail * SR)
    ir = rng.standard_normal(n) * np.exp(-np.arange(n) / (tail * SR / 5))
    ir = lp(ir, fc)
    ir /= np.sqrt(np.sum(ir ** 2)) + 1e-9
    N = 1 << int(math.ceil(math.log2(len(x) + n)))
    y = np.fft.irfft(np.fft.rfft(x, N) * np.fft.rfft(ir, N), N)[: len(x) + n]
    return np.concatenate([x, np.zeros(n)]) + wet * y


# ------------------------------------------------------------------ the guns
# shot times (seconds) in each source recording, from onset analysis; each time = one variation
AK = ("136399", [4.62, 10.15, 14.77, 19.64, 24.11, 26.33])
HK416 = ("592263", [3.92, 5.38, 9.56])
AR15 = ("427598", [0.03])
RIFLE = ("710084", [0.83])           # felix.blume, Schoeps MS, one clean shot with a long outdoor tail
MAUSER = ("802675", [0.04])
NINE = ("731942", [8.19, 3.71, 5.59])
NINE_CLOSE = ("377786", [27.21, 31.22, 35.65])
COLT45 = ("368806", [0.24, 8.15, 16.44, 24.55])
SHOT20 = ("427595", [0.05])
SHOT20_FOREST = ("410551", [0.70])
SHOT_PHEASANT = ("435405", [0.54, 1.64])
NAILER = ("535621", [11.62, 19.38, 14.56])
AIR_NAILER = ("131304", [0.22])
AIR_CANNON = ("870746", [2.28, 3.38, 5.27])
GL = ("834235", [0.60, 1.16])
TASER = ("403253", [3.07, 4.84, 7.10, 0.92])
WELD_SPARK = ("396240", [0.12, 1.56, 0.78])
WELDER = ("379913", [13.0, 15.5, 21.0])
SPARKS35KV = ("396470", [0.06])
CAP_DISCHARGE = ("831913", [0.04])
BOW = ("536068", [0.04])
LONGBOW = ("394179", [0.10])
BOTTLE_ROCKET = ("404435", [12.10])
SIZZLE = ("436470", [0.02])
AIR_CAN = ("393901", [0.5])
PUMP = ("796560", [2.27, 0.19, 6.38])
LEVER = [("523401", 0.10), ("523402", 0.10)]


def shot(s, k, dur, ratio=1.0):
    sid, times = s
    return pitch(cut(sid, times[k % len(times)], dur / ratio), ratio)


def rifle_body(x, low_db=0.0, drive=0.0, hpf=60):
    x = hp(x, hpf)
    if low_db:
        x = shelf_low(x, 180, low_db)
    if drive:
        x = soft(norm(x), drive)
    return x


# each recipe: k (variation index) -> near signal
def g_skitter(k):
    return rifle_body(shot(NINE, k, 0.9, 1.07), hpf=140)


def g_buzzsaw(k):
    return rifle_body(shot(COLT45, k, 1.1, 1.0), low_db=2, hpf=90)


def g_rivet(k):
    if k == 2:
        x = shot(AIR_NAILER, 0, 0.6, 1.0)
    else:
        x = shot(NAILER, k, 0.55, 1.0)
    return hp(x, 120)


def g_scrapper(k):
    x = shot(AK, k, 1.4, 0.97)
    rattle = hp(cut("393732", 4.99, 0.3), 1500)
    return layer(1.4, (rifle_body(x, 1.5), 0, 1.0), (rattle, 0.03, 0.12))


def g_cinder(k):
    x = shot(HK416, k, 1.3, 1.02)
    hiss = hp(cut("436470", 0.25, 0.7, fade=0.4, exact=True), 2500)
    return layer(1.3, (rifle_body(x), 0, 1.0), (hiss, 0.04, 0.10))


def g_valkyrie(k):
    return rifle_body(pitch(cut("427598", 0.03, 0.9), [1.0, 1.035, 0.97][k % 3]), hpf=80)


def g_apex(k):
    return rifle_body(shot(AK, k + 3, 1.6, 0.93), low_db=4, drive=1.3)


def g_overclock(k):
    return rifle_body(pitch(cut("710084", 0.83, 1.6), [0.91, 0.93, 0.95][k % 3]), low_db=3, drive=1.2)


def g_vented(k):
    x = rifle_body(pitch(cut("710084", 0.83, 1.6), [0.96, 0.98, 1.0][k % 3]), low_db=3, drive=1.3)
    vent = hp(cut("393901", 0.6, 0.45, fade=0.3, exact=True), 1200)
    return layer(1.6, (x, 0, 1.0), (vent, 0.05, 0.14))


def g_breacher(k):
    boom = rifle_body(pitch(cut("427595", 0.05, 1.6), [0.9, 0.88, 0.92][k % 3]), low_db=4, drive=1.4)
    pump = cut("796560", PUMP[1][k % 3], 0.65, fade=0.15)
    return layer(1.6, (boom, 0, 1.0), (pump, 0.48, 0.45))


def g_shrapnel(k):
    if k == 2:
        x = cut("410551", 0.70, 1.5)
    else:
        x = shot(SHOT_PHEASANT, k, 1.2, 0.95)
    return rifle_body(x, low_db=3, drive=1.2)


def g_slag(k):
    boom = rifle_body(pitch(cut("410551", 0.70, 1.8), [0.8, 0.78, 0.83][k % 3]), low_db=5, drive=1.6)
    hiss = hp(cut("436470", 0.05, 1.2, fade=0.6, exact=True), 1800)
    return layer(1.8, (boom, 0, 1.0), (hiss, 0.06, 0.25))


def g_kinetic(k):
    cannon = pitch(cut("870746", AIR_CANNON[1][k % 3], 1.4), 0.9)
    punch = rifle_body(pitch(cut("427595", 0.05, 1.2), 0.72), low_db=6, drive=1.5)
    return layer(1.6, (hp(cannon, 40), 0, 1.0), (punch, 0, 0.6))


def g_long_line(k):
    return rifle_body(pitch(cut("802675", 0.04, 1.6), [1.0, 1.03, 0.98][k % 3]), hpf=70)


def g_vulture(k):
    return rifle_body(pitch(cut("710084", 0.83, 2.4), [1.0, 0.98, 1.02][k % 3]), low_db=2)


def g_deadeye(k):
    x = rifle_body(pitch(cut("802675", 0.04, 1.6), [0.93, 0.91, 0.95][k % 3]), low_db=2)
    sid, t = LEVER[k % 2]
    lever = cut(sid, t, 0.85, fade=0.15)
    return layer(1.6, (x, 0, 1.0), (lever, 0.42, 0.5))


def g_rail(k):
    crack = rifle_body(pitch(cut("710084", 0.83, 1.6), 1.08), hpf=200)
    spark = cut("396470", 0.06, 0.3, fade=0.15)
    thump = lp(cut("831913", 0.04, 0.6, fade=0.3), 400)
    zap = cut("403253", TASER[1][k % 4], 0.35, fade=0.2)
    return layer(1.6, (crack, 0.012, 0.85), (spark, 0, 0.5), (thump, 0, 0.9), (zap, 0.005, 0.35))


def g_proto(k):
    crack = rifle_body(pitch(cut("710084", 0.83, 1.8), 1.0), low_db=3, drive=1.3)
    spark = cut("396470", 0.06, 0.35, fade=0.15)
    thump = lp(cut("831913", 0.04, 0.8, fade=0.4), 350)
    zap = cut("403253", TASER[1][(k + 1) % 4], 0.5, fade=0.25)
    return layer(1.8, (crack, 0.015, 0.9), (spark, 0, 0.6), (thump, 0, 1.0), (zap, 0.0, 0.55))


def g_jolt(k):
    zap = hp(cut("403253", TASER[1][k % 4], 0.28, fade=0.12), 300)
    snap = cut("396240", 0.12, 0.08, fade=0.05)
    return layer(0.3, (zap, 0, 1.0), (snap, 0, 0.5))


def g_arc(k):
    spark = cut("396240", WELD_SPARK[1][k % 3], 0.14, fade=0.06)
    buzz = cut("379913", WELDER[1][k % 3], 0.14, fade=0.06, exact=True)
    return layer(0.15, (spark, 0, 0.8), (buzz, 0, 0.7))


def g_hyper(k):
    spark = pitch(cut("396240", WELD_SPARK[1][(k + 1) % 3], 0.16, fade=0.06), 1.12)
    buzz = pitch(cut("379913", WELDER[1][(k + 1) % 3], 0.16, fade=0.06, exact=True), 1.12)
    hv = cut("396470", 0.06, 0.15, fade=0.08)
    return layer(0.16, (spark, 0, 0.8), (buzz, 0, 0.6), (hv, 0, 0.4))


def g_thumper(k):
    x = cut("834235", GL[1][k % 2], 0.55, fade=0.25)
    return shelf_low(hp(x, 50), 200, 3)


def g_harpoon(k):
    punch = pitch(cut("131304", 0.22, 0.6), [0.7, 0.68, 0.73][k % 3])
    twang = pitch(cut("536068", 0.04, 0.25, fade=0.1), 0.85)
    string = pitch(cut("394179", 0.10, 0.25, fade=0.1), 0.75)
    return layer(0.8, (punch, 0, 1.0), (twang, 0.005, 0.8), (string, 0.01, 0.5))


def g_launcher(k):
    rocket = pitch(cut("404435", 12.10, 2.6, fade=1.2), 0.75)
    blast = pitch(cut("870746", AIR_CANNON[1][k % 3], 1.2), 0.85)
    boom = rifle_body(pitch(cut("427595", 0.05, 1.2), 0.62), low_db=5)
    return layer(2.6, (blast, 0, 0.9), (boom, 0, 0.5), (rocket, 0.03, 0.8))


GUNS = {
    "skitter": g_skitter, "buzzsaw_45": g_buzzsaw, "rivet_9": g_rivet, "scrapper_556": g_scrapper,
    "cinder_7": g_cinder, "valkyrie_m": g_valkyrie, "apex_47": g_apex, "overclock_lmg": g_overclock,
    "vented_overclock": g_vented, "breacher_12": g_breacher, "shrapnel_8": g_shrapnel, "slag_hammer": g_slag,
    "kinetic_0": g_kinetic, "long_line": g_long_line, "vulture_308": g_vulture, "deadeye_mk2": g_deadeye,
    "rail_spike": g_rail, "proto_rail_spike": g_proto, "jolt_x": g_jolt, "arc_welder": g_arc,
    "hyper_arc_welder": g_hyper, "thumper_gl": g_thumper, "harpoon_x": g_harpoon, "apex_launcher": g_launcher,
}
DEFAULT_GUN = "valkyrie_m"
ENERGY = {"jolt_x", "arc_welder", "hyper_arc_welder"}
SHOTGUNS = {"breacher_12", "shrapnel_8", "slag_hammer", "kinetic_0"}
PISTOLS = {"skitter", "buzzsaw_45", "rivet_9"}


def far(gun, k):
    """real distant shots, shaped per gun"""
    if gun in ENERGY:
        x = lp(GUNS[gun](k), 1800)
        return room(x, 0.8, 0.3, 1200, seed=k)
    if gun in SHOTGUNS or gun in ("apex_launcher", "thumper_gl"):
        base = cut("410551", 0.70, 3.0, fade=1.5)
        ratio = {"breacher_12": 0.92, "shrapnel_8": 1.0, "slag_hammer": 0.8, "kinetic_0": 0.7, "apex_launcher": 0.65, "thumper_gl": 1.1}[gun]
    elif gun in PISTOLS or gun == "harpoon_x":
        base = cut("377789", [0.62, 10.74, 15.31][k % 3], 3.0, fade=1.5)
        ratio = 1.05
    else:
        base = cut("427597", 0.59, 3.2, fade=1.5) if k % 2 == 0 else cut("404816", 0.12, 2.7, fade=1.2)
        ratio = {"apex_47": 0.92, "overclock_lmg": 0.9, "vented_overclock": 0.94, "vulture_308": 0.95,
                 "rail_spike": 1.0, "proto_rail_spike": 0.95, "deadeye_mk2": 0.95}.get(gun, 1.0)
    x = lp(pitch(base, ratio), 1400, 3)
    return room(x, 1.6, 0.25, 700, seed=k + 7)


# ------------------------------------------------------------------ foley: reloads, dry fire, equip
def reload(gun, end):
    if gun in ("breacher_12", "kinetic_0", "shrapnel_8"):
        x = cut("707783", [0.22, 2.35][1 if end else 0], 0.9, fade=0.2) if not end else cut("796560", 2.27, 0.8, fade=0.2)
    elif gun == "slag_hammer":
        x = cut("802673", 0.11, 0.5) if not end else cut("802673", 1.03, 0.6)
        x = pitch(x, 0.8)
    elif gun == "deadeye_mk2":
        x = cut("523402", 0.10, 1.0) if end else cut("567612", 20.06, 0.6)
    elif gun in ("rail_spike", "proto_rail_spike"):
        x = cut("802673", 0.11, 0.6) if not end else layer(0.9, (cut("802673", 1.03, 0.6), 0, 1.0), (cut("396470", 0.06, 0.3), 0.3, 0.4))
    elif gun in ENERGY:
        x = cut("393732", 3.06, 0.9) if not end else layer(0.9, (cut("588734", 0.94, 0.9), 0, 1.0), (cut("403253", 3.07, 0.3), 0.5, 0.3))
    elif gun in ("skitter", "buzzsaw_45"):
        x = cut("567612", 5.95, 1.0) if not end else cut("567612", 16.45, 1.0)
    else:  # rifles, LMGs, nail gun, launchers, harpoon
        x = cut("393732", 3.06, 1.0) if not end else layer(1.4, (cut("588734", 0.94, 0.9), 0, 1.0), (cut("393732", 9.19, 0.6), 0.6, 0.8))
        if gun in ("overclock_lmg", "vented_overclock", "apex_launcher", "thumper_gl"):
            x = pitch(x, 0.9)
    return x


def dry(gun):
    if gun in ENERGY:
        return cut("403253", 0.92, 0.12, fade=0.08) * 0.5
    return cut("460852", 0.32, 0.35, fade=0.15)


def equip():
    return cut("393732", 6.95, 0.7, fade=0.3)


# ------------------------------------------------------------------ output

def write(name, x, sr, level=0.97):
    path = os.path.join(OUT, name + ".wav")
    B.write_wav(path, B.trim_tail(norm(resample(x, sr), level), sr), sr)


def build():
    os.makedirs(OUT, exist_ok=True)
    for f in os.listdir(OUT):          # the synthesized gun placeholders are replaced by these
        if f.startswith("SW_Gun_"):
            os.remove(os.path.join(OUT, f))
    count = 0
    for gun in list(GUNS) + ["Default"]:
        g = DEFAULT_GUN if gun == "Default" else gun
        auto = g in ("skitter", "rivet_9", "buzzsaw_45", "scrapper_556", "cinder_7", "valkyrie_m", "apex_47",
                     "overclock_lmg", "vented_overclock", "jolt_x", "arc_welder", "hyper_arc_welder")
        nvar = 3 if auto or g in ("breacher_12", "shrapnel_8", "slag_hammer", "kinetic_0", "vulture_308", "long_line", "deadeye_mk2") else 2
        for k in range(nvar):
            write("SW_Gun_%s_Fire_%02d" % (gun, k + 1), GUNS[g](k), SR)
            count += 1
        for k in range(2):
            write("SW_Gun_%s_Fire_Far_%02d" % (gun, k + 1), far(g, k), SR_FAR, 0.85)
            count += 1
        if gun != "apex_launcher":
            write("SW_Gun_%s_ReloadStart_01" % gun, reload(g, False), SR_MECH, 0.8)
            write("SW_Gun_%s_ReloadEnd_01" % gun, reload(g, True), SR_MECH, 0.8)
            count += 2
    # shared cues
    for k in range(3):
        x = layer(0.7, (lp(GUNS["skitter"](k), 700) * 0.35, 0, 1.0), (hp(cut("567612", 16.45, 0.25), 1500), 0.01, 0.6))
        write("SW_Gun_Default_FireSuppressed_%02d" % (k + 1), x, SR)
    write("SW_Gun_Default_FireSuppressed_Far_01", lp(GUNS["skitter"](0), 500) * 0.3, SR_FAR, 0.5)
    for k in range(2):
        write("SW_Gun_Default_Dry_%02d" % (k + 1), pitch(dry("x"), [1.0, 1.06][k]), SR_MECH, 0.6)
        write("SW_Gun_Default_Equip_%02d" % (k + 1), pitch(equip(), [1.0, 0.95][k]), SR_MECH, 0.6)
    for gun in ENERGY:
        write("SW_Gun_%s_Dry_01" % gun, dry(gun), SR_MECH, 0.6)
    write("SW_Gun_kinetic_0_Blowback_01", lp(pitch(cut("870746", 2.28, 1.2), 0.75), 1500), SR_MECH, 0.8)
    count += 10
    print("wrote %d gun sounds to %s" % (count, OUT))


def preview(folder):
    os.makedirs(os.path.join(folder, "audio"), exist_ok=True)
    sys.path.insert(0, HERE)
    import vectra_gun_sounds as V
    rows = []
    for gun, (name, kind, refire, isauto) in V.GUN_INFO.items():
        shots = 6 if isauto else (3 if refire < 0.6 else 2)
        gap = refire if isauto else max(refire + 0.35, 0.7 if refire < 0.6 else 1.3)
        files = {}
        for is_far in (False, True):
            parts = []
            for i in range(shots):
                x = far(gun, i) if is_far else GUNS[gun](i)
                parts.append((norm(x), i * gap, 1.0))
            y = norm(layer(0, *parts), 0.6 if is_far else 0.9)
            base = "%s%s" % (gun, "_far" if is_far else "")
            wav = os.path.join(folder, "audio", base + ".wav")
            B.write_wav(wav, y, SR)
            subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", wav, "-codec:a", "libmp3lame", "-q:a", "4",
                            os.path.join(folder, "audio", base + ".mp3")], check=True)
            os.remove(wav)
            files[is_far] = "audio/%s.mp3" % base
        rows.append(dict(id=gun, name=name, type=kind, auto=isauto, near=files[False], far=files[True]))
        print("  " + name)
    json.dump(rows, open(os.path.join(folder, "guns.json"), "w"), indent=1)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview", default="")
    a = ap.parse_args()
    build()
    if a.preview:
        preview(a.preview)
