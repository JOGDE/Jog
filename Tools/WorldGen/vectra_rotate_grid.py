"""
Makes the biome grid for a rotated copy of the island (one per wipe).

vectra_make_wipe_maps.py turns the whole map (landscape, outposts, spawns) around the
island centre by 120 or 240 degrees, so every biome ends up somewhere new while the volcano
stays in the middle. The game picks its resource spawns from a biome grid, so each copy needs
a grid turned the same way:

  python vectra_rotate_grid.py --degrees 120 --map Lvl_Vectra_W2
  python vectra_rotate_grid.py --degrees 240 --map Lvl_Vectra_W3

writes WorldGen/Vectra_BiomeGrid_<map>.txt, which the game loads for that map.
Plain Python, no packages needed.
"""

import argparse
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
WORLDGEN = os.path.normpath(os.path.join(HERE, "..", "..", "WorldGen"))


def rotate_grid(src_path, dst_path, degrees):
    with open(src_path, "r") as f:
        lines = [l.rstrip("\r\n") for l in f]

    header = lines[0].split()
    assert header[0] == "VECTRA_BIOME_GRID", "not a biome grid"
    size = int(header[1])
    min_x, min_y, extent = float(header[2]), float(header[3]), float(header[4])
    rows = lines[1:1 + size]

    cx = min_x + extent * 0.5
    cy = min_y + extent * 0.5
    step = extent / (size - 1)

    # Unreal yaw rotates (x, y) -> (x cos - y sin, x sin + y cos). For each output cell we look up
    # where it came from by rotating back.
    a = math.radians(-degrees)
    ca, sa = math.cos(a), math.sin(a)

    out = []
    for row in range(size):
        y = min_y + row * step - cy
        line = []
        for col in range(size):
            x = min_x + col * step - cx
            sx = x * ca - y * sa + cx
            sy = x * sa + y * ca + cy
            scol = int(round((sx - min_x) / step))
            srow = int(round((sy - min_y) / step))
            if 0 <= scol < size and 0 <= srow < size:
                line.append(rows[srow][scol])
            else:
                line.append("w")   # outside the old map: sea
        out.append("".join(line))

    with open(dst_path, "w", newline="\n") as f:
        f.write(lines[0] + "\n")
        f.write("\n".join(out) + "\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--degrees", type=float, required=True)
    ap.add_argument("--map", required=True, help="map name, e.g. Lvl_Vectra_W2")
    ap.add_argument("--src", default=os.path.join(WORLDGEN, "Vectra_BiomeGrid.txt"))
    a = ap.parse_args()

    dst = os.path.join(WORLDGEN, "Vectra_BiomeGrid_%s.txt" % a.map)
    rotate_grid(a.src, dst, a.degrees)
    print("wrote", dst)


if __name__ == "__main__":
    main()
