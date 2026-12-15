"""
Vectra world generator.

Makes a ~3 km island with a volcanic core in the middle and three biomes
(snow, desert, jungle) arranged around it. The order of the three outer biomes
is shuffled by the seed, so each wipe can get a new layout.

Outputs (in the output folder):
  Vectra_Height.png    16-bit heightmap for Unreal (import with Z scale 100, X/Y scale 150)
  Vectra_Color.png     colour map used by the blockout landscape material
  Vectra_Biomes.png    RGBA biome weights (R snow, G desert, B jungle, A volcanic)
  Vectra_Preview.png   small preview with POIs, road and river drawn on
  Vectra_MapData.json  POIs, spawn points, river and road paths in normalised map coordinates

Usage:
  python vectra_worldgen.py --seed 1234 --out ./out
"""

import argparse
import json
import math
import os

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

# ---------------------------------------------------------------- constants

SIZE = 2017                 # vertices per side (a standard Unreal landscape size)
METERS_PER_PX = 1.5         # landscape X/Y scale 150 -> 3024 m across
Z_SCALE_UNITS_PER_M = 128   # with landscape Z scale 100: 128 height units = 1 m, 32768 = sea level
SEA_LEVEL = 0.0

DESERT_HILLS_M = 22.0       # extra rolling hills (snow and volcano untouched)
JUNGLE_HILLS_M = 26.0
MAX_SLOPE_DEG = 38.0        # players walk up to 48 deg (see VectraMovementComponent), so everything is reachable

BIOMES = ["snow", "desert", "jungle"]   # the outer three; volcanic is always the centre


# ---------------------------------------------------------------- noise

_spectral_cache = {}


def _freq_grid(size):
    if size not in _spectral_cache:
        m = 1 << (size - 1).bit_length()
        f = np.fft.fftfreq(m) * m                       # cycles across the padded map
        fx, fy = np.meshgrid(f, f)
        _spectral_cache[size] = (m, np.sqrt(fx * fx + fy * fy).astype(np.float32))
    return _spectral_cache[size]


def band_noise(rng, size, fmin, fmax, beta=2.0):
    """Isotropic noise with features between fmin and fmax cycles across the map. Roughly [-1, 1]."""
    m, f = _freq_grid(size)
    scale = m / size
    lo, hi = fmin * scale, fmax * scale
    amp = np.where((f >= lo) & (f <= hi), np.power(np.maximum(f, 1e-3), -beta / 2.0), 0.0).astype(np.float32)
    phase = rng.uniform(0, 2 * np.pi, f.shape).astype(np.float32)
    spec = amp * np.exp(1j * phase)
    n = np.real(np.fft.ifft2(spec))[:size, :size].astype(np.float32)
    n /= (2.5 * n.std() + 1e-9)
    return np.clip(n, -1.0, 1.0)


def fbm(rng, size, base_cells, octaves, gain=0.5):
    """Terrain-like fractal noise, roughly [-1, 1]."""
    beta = 2.0 * math.log2(1.0 / gain) + 2.0 if gain != 0.5 else 2.0
    fmax = min(base_cells * (2 ** octaves), size / 14.0)    # nothing finer than ~20 m: no gravel look
    return band_noise(rng, size, base_cells * 0.5, max(fmax, base_cells * 1.5), beta=beta)


def ridged(rng, size, base_cells, octaves):
    """Sharp mountain ridges in [0, 1]."""
    total = np.zeros((size, size), np.float32)
    amp, norm, cells = 1.0, 0.0, base_cells
    for _ in range(octaves):
        n = 1.0 - np.abs(band_noise(rng, size, cells * 0.7, cells * 1.4))
        total += amp * n * n
        norm += amp
        amp *= 0.5
        cells *= 2
        if cells > size / 16:
            break
    return total / norm


def limit_slopes(height, max_deg):
    """Make sure no part of the terrain is steeper than max_deg (uses slope_limit.so, built from slope_limit.c)"""
    import ctypes
    here = os.path.dirname(os.path.abspath(__file__))
    lib = ctypes.CDLL(os.path.join(here, "slope_limit.so"))
    n = height.shape[0]
    d = math.tan(math.radians(max_deg)) * METERS_PER_PX
    ptr = ctypes.POINTER(ctypes.c_float)

    lower = np.ascontiguousarray(height, dtype=np.float32)
    upper = lower.copy()
    lib.lower_envelope(lower.ctypes.data_as(ptr), ctypes.c_int(n), ctypes.c_float(d))
    lib.upper_envelope(upper.ctypes.data_as(ptr), ctypes.c_int(n), ctypes.c_float(d))
    out = 0.5 * (lower + upper)

    # a light blur rounds off the creases; blurring can't make a slope steeper
    return ndimage.gaussian_filter(out.astype(np.float64), 3.0)


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


# ---------------------------------------------------------------- generator

def generate(seed, out_dir):
    rng = np.random.default_rng(seed)
    os.makedirs(out_dir, exist_ok=True)

    N = SIZE
    c = (N - 1) / 2.0
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    dx, dy = xx - c, yy - c
    r = np.sqrt(dx * dx + dy * dy) / c                 # 0 centre, 1 edge midpoint
    theta = np.arctan2(dy, dx)                          # -pi..pi, 0 = east, +pi/2 = south (image y down)
    theta_w = theta + 0.45 * fbm(rng, N, 2, 3)          # wobbly biome borders instead of pie slices

    # ---------- layout: shuffle the three outer biomes, rotate the whole wheel
    order = list(rng.permutation(BIOMES))
    rotation = rng.uniform(0, 2 * math.pi)
    sector_centres = {b: (rotation + i * 2 * math.pi / 3) for i, b in enumerate(order)}

    island_r = 0.86                                    # coast distance from centre (in r units)
    volcano_r = 0.30                                   # volcanic biome radius

    # ---------- coastline
    coast = island_r + 0.10 * fbm(rng, N, 2, 3) + 0.025 * band_noise(rng, N, 8, 20)
    land = smoothstep(coast + 0.02, coast - 0.04, r)    # 1 on land, 0 at sea

    # ---------- biome weights
    weights = {}
    blend = math.radians(14)
    for b, ang in sector_centres.items():
        d = np.abs(np.angle(np.exp(1j * (theta_w - ang))))        # angular distance
        weights[b] = smoothstep(math.pi / 3 + blend, math.pi / 3 - blend, d).astype(np.float32)
    total = sum(weights.values()) + 1e-6
    for b in weights:
        weights[b] /= total

    v_edge = volcano_r + 0.05 * fbm(rng, N, 3, 3)
    w_volc = smoothstep(v_edge + 0.07, v_edge - 0.03, r).astype(np.float32)
    for b in weights:
        weights[b] *= (1.0 - w_volc)

    # ---------- per-biome terrain (metres)
    base = 6.0 + 5.0 * fbm(rng, N, 6, 4)

    # snow: big ridged mountains, highest toward the outer ring, a rim of cliffs before the coast
    mountain_band = smoothstep(0.30, 0.55, r) * smoothstep(coast + 0.02, coast - 0.16, r)
    h_snow = base + 14.0 + 230.0 * ridged(rng, N, 5, 6) ** 2.0 * mountain_band + 8.0 * fbm(rng, N, 16, 4)

    # desert: stepped mesas with steep cliffs and flat canyon floors
    mesa_n = band_noise(rng, N, 3, 10)
    mesa_n2 = band_noise(rng, N, 6, 16)
    mesas = (smoothstep(0.16, 0.22, mesa_n) * 34.0 +              # big flat-topped mesas with sheer sides
             smoothstep(0.40, 0.46, mesa_n2) * smoothstep(0.1, 0.2, mesa_n) * 22.0)   # buttes on top
    h_desert = base + 5.0 + mesas * smoothstep(0.30, 0.48, r) + 4.0 * band_noise(rng, N, 6, 24)

    # jungle: low rolling hills with a few rocky outcrops
    h_jungle = base + 4.0 + 26.0 * (fbm(rng, N, 5, 3) * 0.5 + 0.5) ** 1.6 + 10.0 * ridged(rng, N, 8, 2) ** 3

    # volcanic: a cone with a crater, lava channels down the flanks, a flat crater floor for the POI
    vr = r / volcano_r
    cone = 135.0 * np.clip(1.0 - vr, 0.0, 1.0) ** 1.25
    crater_floor = 62.0
    crater = smoothstep(0.30, 0.18, vr)
    h_volc = np.maximum(cone, 20.0 * smoothstep(1.3, 0.8, vr)) + 4.0 * fbm(rng, N, 30, 3)
    h_volc = h_volc * (1.0 - crater) + crater_floor * crater
    lava_noise = 1.0 - np.abs(band_noise(rng, N, 14, 30))
    lava_zones = band_noise(rng, N, 4, 8) > 0.05                   # lava only on some flanks
    channels = (lava_noise > 0.975) & lava_zones & (vr > 0.36) & (vr < 0.85)
    h_volc = h_volc - 5.0 * ndimage.gaussian_filter(channels.astype(np.float32), 2.5)

    # extra rolling hills in the desert and jungle (own random stream, so the layout, POIs and river don't move)
    hill_rng = np.random.default_rng(seed + 9001)
    hills_d = (fbm(hill_rng, N, 10, 3) * 0.5 + 0.5) ** 1.4
    hills_j = (fbm(hill_rng, N, 12, 3) * 0.5 + 0.5) ** 1.3
    inland = smoothstep(coast - 0.03, coast - 0.12, r)             # keep the beaches low
    h_desert = h_desert + DESERT_HILLS_M * hills_d * inland
    h_jungle = h_jungle + JUNGLE_HILLS_M * hills_j * inland

    height = (weights["snow"] * h_snow + weights["desert"] * h_desert +
              weights["jungle"] * h_jungle + w_volc * h_volc)

    # ---------- coast: beaches then sea floor
    beach = smoothstep(coast - 0.035, coast - 0.005, r)
    height = height * (1.0 - beach) + (1.5 + 1.0 * fbm(rng, N, 40, 2)) * beach
    height = height * land + (-22.0 + 6.0 * fbm(rng, N, 10, 3)) * (1.0 - land)

    # ---------- points of interest
    def to_px(ang, rad):
        return (c + math.cos(ang) * rad * c, c + math.sin(ang) * rad * c)

    pois = [{
        "name": "Caldera Foundry", "biome": "volcanic", "tier": 3,
        "px": [c, c], "radius_m": 110.0,
    }]
    main_names = {"snow": "Radar Station", "desert": "Mining Camp", "jungle": "River Docks"}
    small_names = {
        "snow": ["Ice Bridge Camp", "Frozen Lumber Yard", "Avalanche Shack"],
        "desert": ["Solar Outpost", "Arch Lookout", "Container Yard"],
        "jungle": ["Mangrove Shacks", "Crashed Cargo", "Canopy Tower"],
    }

    for b, ang in sector_centres.items():
        pois.append({"name": main_names[b], "biome": b, "tier": 2,
                     "px": list(to_px(ang + rng.uniform(-0.25, 0.25), rng.uniform(0.56, 0.64))),
                     "radius_m": 75.0})

        placed = 0
        for attempt in range(200):
            if placed >= 3:
                break
            a = ang + rng.uniform(-0.85, 0.85)
            rad = rng.uniform(0.40, 0.78)
            p = to_px(a, rad)
            if all(math.dist(p, q["px"]) * METERS_PER_PX > 380 for q in pois):
                pois.append({"name": small_names[b][placed], "biome": b, "tier": 1,
                             "px": list(p), "radius_m": 35.0})
                placed += 1

    # ---------- river: from the snow mountains, around the volcano, out through the jungle
    snow_ang, jungle_ang = sector_centres["snow"], sector_centres["jungle"]
    turn = np.angle(np.exp(1j * (jungle_ang - snow_ang)))          # shortest way round
    way = [to_px(snow_ang, 0.74)]
    for t in np.linspace(0.15, 0.85, 4):
        way.append(to_px(snow_ang + turn * t, volcano_r + 0.10 + 0.03 * math.sin(t * 9)))
    way.append(to_px(jungle_ang + 0.15 * np.sign(turn), 0.62))
    way.append(to_px(jungle_ang + 0.20 * np.sign(turn), 1.05))

    def catmull(points, steps=60):
        pts = [points[0]] + points + [points[-1]]
        out = []
        for i in range(1, len(pts) - 2):
            p0, p1, p2, p3 = map(np.array, pts[i - 1:i + 3])
            for s in np.linspace(0, 1, steps, endpoint=False):
                s2, s3 = s * s, s * s * s
                out.append(0.5 * (2 * p1 + (-p0 + p2) * s + (2 * p0 - 5 * p1 + 4 * p2 - p3) * s2 + (-p0 + 3 * p1 - 3 * p2 + p3) * s3))
        out.append(np.array(points[-1]))
        return np.array(out)

    river = catmull(way)
    wiggle = fbm(rng, 256, 6, 3)[0]
    normals = np.gradient(river, axis=0)[:, ::-1] * np.array([1, -1])
    normals /= (np.linalg.norm(normals, axis=1, keepdims=True) + 1e-6)
    river = river + normals * (wiggle[np.linspace(0, 255, len(river)).astype(int)] * 25.0)[:, None]

    river_mask = np.zeros((N, N), bool)
    for (x, y) in river:
        xi, yi = int(round(x)), int(round(y))
        if 0 <= xi < N and 0 <= yi < N:
            river_mask[yi, xi] = True
    river_t = np.zeros((N, N), np.float32)
    for i, (x, y) in enumerate(river):
        xi, yi = int(round(x)), int(round(y))
        if 0 <= xi < N and 0 <= yi < N:
            river_t[yi, xi] = i / (len(river) - 1)

    dist_px, idx = ndimage.distance_transform_edt(~river_mask, return_indices=True)
    dist_m = dist_px * METERS_PER_PX
    t_near = river_t[idx[0], idx[1]]

    river_half_width = 9.0 + 9.0 * t_near            # narrow mountain stream -> wide delta
    bank = 55.0
    bed = 34.0 * (1.0 - t_near) ** 1.2 - 3.0                     # falls from the mountains to the sea
    carve_to = bed + np.clip((dist_m - river_half_width) / bank, 0, 1) ** 1.5 * 40.0
    carve = smoothstep(river_half_width + bank * 1.6, river_half_width, dist_m)
    height = np.where(carve > 0, np.minimum(height, carve_to * carve + height * (1 - carve)), height)
    water = dist_m < river_half_width

    # ---------- flatten POI pads (keep the crater floor as is)
    for p in pois:
        if p["biome"] == "volcanic":
            p["height_m"] = crater_floor
            continue
        px, py = p["px"]
        rad_px = p["radius_m"] / METERS_PER_PX
        y0, y1 = int(max(0, py - rad_px * 2)), int(min(N, py + rad_px * 2))
        x0, x1 = int(max(0, px - rad_px * 2)), int(min(N, px + rad_px * 2))
        sub = height[y0:y1, x0:x1]
        d = np.sqrt((xx[y0:y1, x0:x1] - px) ** 2 + (yy[y0:y1, x0:x1] - py) ** 2)
        pad_h = max(float(np.median(sub[d < rad_px])), 3.0)
        w = smoothstep(rad_px * 1.9, rad_px, d)
        height[y0:y1, x0:x1] = sub * (1 - w) + pad_h * w
        p["height_m"] = pad_h

    # ---------- ring road linking the three main outposts and the volcano rim
    road_pts = []
    for i in range(1441):
        a = math.radians(i * 0.25)
        rad = 0.52 + 0.035 * math.sin(a * 5 + seed % 7)
        road_pts.append(to_px(a, rad))
    road_mask = np.zeros((N, N), bool)
    for (x, y) in road_pts:
        road_mask[int(round(y)), int(round(x))] = True
    road_dist = ndimage.distance_transform_edt(~road_mask) * METERS_PER_PX
    smooth_h = ndimage.gaussian_filter(height, 14)
    road_w = smoothstep(9.0, 4.0, road_dist) * (~water)
    height = height * (1 - road_w) + smooth_h * road_w

    # ---------- final smoothing pass to soften noise seams
    height = ndimage.gaussian_filter(height, 0.8)

    # ---------- every slope walkable: no cliff steeper than MAX_SLOPE_DEG anywhere.
    # Average of the two slope-limited envelopes (cliff tops cut down, cliff feet filled up),
    # so mesas and canyons keep their shape but turn into steep, climbable ramps
    height = limit_slopes(height, MAX_SLOPE_DEG)
    for p in pois:
        px, py = p["px"]
        p["height_m"] = float(height[int(round(py)), int(round(px))])

    # ---------- spawn points on beaches, spread around the island
    spawns = []
    coast_band = (height > 0.6) & (height < 4.0) & (land > 0.5)
    for i in range(64):
        a = rotation + i * 2 * math.pi / 64
        for rad in np.linspace(island_r + 0.16, island_r - 0.2, 160):
            x, y = to_px(a, rad)
            xi, yi = int(x), int(y)
            if 0 <= xi < N and 0 <= yi < N and coast_band[yi, xi]:
                spawns.append({"px": [x, y], "height_m": float(height[yi, xi])})
                break

    # ---------- slope (for colour)
    gy, gx = np.gradient(height, METERS_PER_PX)
    slope = np.sqrt(gx * gx + gy * gy)

    # ---------- colour map
    def col(rgb):
        return np.array(rgb, np.float32) / 255.0

    snow_c = col([232, 238, 245]); snow_rock = col([120, 124, 130])
    sand_c = col([206, 150, 96]);  mesa_c = col([168, 84, 52])
    jungle_c = col([62, 104, 42]); jungle_dark = col([38, 70, 30])
    basalt = col([48, 42, 40]);    lava = col([235, 90, 20])
    beach_c = col([214, 196, 150]); sea_c = col([22, 58, 84]); river_c = col([40, 92, 120])
    road_c = col([120, 96, 70])

    tint = fbm(rng, N, 50, 2)[..., None] * 0.06
    steep = smoothstep(0.55, 1.1, slope)[..., None]

    color = (weights["snow"][..., None] * (snow_c * (1 - steep) + snow_rock * steep) +
             weights["desert"][..., None] * (sand_c * (1 - steep) + mesa_c * steep) +
             weights["jungle"][..., None] * (jungle_c * (1 - steep * 0.6) + jungle_dark * steep * 0.6) +
             w_volc[..., None] * basalt)
    lava_glow = (ndimage.gaussian_filter(channels.astype(np.float32), 2) * w_volc)[..., None]
    crater_glow = (smoothstep(0.34, 0.28, vr) * smoothstep(0.18, 0.24, vr))[..., None]
    color = color * (1 - np.clip(lava_glow + crater_glow, 0, 1)) + lava * np.clip(lava_glow + crater_glow, 0, 1)
    color = color + tint
    beach_w = (beach * land)[..., None] * (1 - w_volc[..., None])
    color = color * (1 - beach_w) + beach_c * beach_w
    rw = (road_w * 0.85)[..., None]
    color = color * (1 - rw) + road_c * rw
    color = np.where((height < SEA_LEVEL)[..., None], sea_c, color)
    color = np.where(water[..., None], river_c, color)
    color_img = (np.clip(color, 0, 1) * 255).astype(np.uint8)

    # ---------- write files
    h16 = np.clip(32768 + height * Z_SCALE_UNITS_PER_M, 0, 65535).astype(np.uint16)
    Image.fromarray(h16).save(os.path.join(out_dir, "Vectra_Height.png"))

    Image.fromarray(color_img).resize((2048, 2048), Image.BILINEAR).save(os.path.join(out_dir, "Vectra_Color.png"))

    biome_rgba = np.stack([weights["snow"], weights["desert"], weights["jungle"], w_volc], -1)
    Image.fromarray((np.clip(biome_rgba, 0, 1) * 255).astype(np.uint8), "RGBA").resize((1024, 1024), Image.BILINEAR) \
        .save(os.path.join(out_dir, "Vectra_Biomes.png"))

    # preview with POIs, spawns and road
    prev = Image.fromarray(color_img).resize((1024, 1024), Image.BILINEAR)
    shade = Image.fromarray((np.clip(0.75 + 0.25 * (gx - gy) / 2.0, 0.4, 1.2) * 200).astype(np.uint8)).resize((1024, 1024))
    prev = Image.blend(prev, Image.merge("RGB", [shade] * 3), 0.25)
    draw = ImageDraw.Draw(prev)
    k = 1024 / N
    for s in spawns:
        x, y = s["px"]
        draw.ellipse([x * k - 3, y * k - 3, x * k + 3, y * k + 3], fill=(255, 255, 255))
    for p in pois:
        x, y = p["px"]
        rr = {3: 9, 2: 7, 1: 5}[p["tier"]]
        draw.ellipse([x * k - rr, y * k - rr, x * k + rr, y * k + rr], outline=(255, 255, 0), width=2)
        draw.text((x * k + rr + 3, y * k - 6), p["name"], fill=(255, 255, 255))
    prev.save(os.path.join(out_dir, "Vectra_Preview.png"))

    def norm(p):
        return [p[0] / (N - 1), p[1] / (N - 1)]

    data = {
        "seed": seed,
        "size_px": N,
        "meters_per_px": METERS_PER_PX,
        "map_size_m": (N - 1) * METERS_PER_PX,
        "layout": {b: math.degrees(a) % 360 for b, a in sector_centres.items()},
        "note": "uv: 0..1 across the landscape (u = X, v = Y). height_m is metres above sea level.",
        "pois": [{"name": p["name"], "biome": p["biome"], "tier": p["tier"], "uv": norm(p["px"]),
                  "radius_m": p["radius_m"], "height_m": p["height_m"]} for p in pois],
        "spawns": [{"uv": norm(s["px"]), "height_m": s["height_m"]} for s in spawns],
        "river": [norm(p) for p in river[::6]],
        "road": [norm(p) for p in road_pts[::12]],
        "height_range_m": [float(height.min()), float(height.max())],
    }
    # biome grid the game reads to scatter trees and ore nodes (s=snow d=desert j=jungle v=volcanic w=water)
    G = 256
    stack = np.stack([weights["snow"], weights["desert"], weights["jungle"], w_volc], 0)
    idx = np.linspace(0, N - 1, G).astype(int)
    small = stack[:, idx][:, :, idx]
    letters = np.array(list("sdjv"))[np.argmax(small, 0)]
    wet = (height[idx][:, idx] < 1.0) | (land[idx][:, idx] < 0.5)
    letters[wet] = "w"
    size_cm = (N - 1) * METERS_PER_PX * 100.0
    with open(os.path.join(out_dir, "Vectra_BiomeGrid.txt"), "w") as f:
        f.write("VECTRA_BIOME_GRID %d %.1f %.1f %.1f\n" % (G, -size_cm / 2, -size_cm / 2, size_cm))
        for row in letters:
            f.write("".join(row) + "\n")

    with open(os.path.join(out_dir, "Vectra_MapData.json"), "w") as f:
        json.dump(data, f, indent=1)

    return data


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--out", default="out")
    a = ap.parse_args()
    d = generate(a.seed, a.out)
    print(json.dumps({k: d[k] for k in ("seed", "map_size_m", "layout", "height_range_m")}, indent=1))
    print(len(d["pois"]), "POIs,", len(d["spawns"]), "spawns")
