#!/usr/bin/env python3
"""Generates GUCHEN's pixel-art launcher icons (pure Python, no imaging library needed).

Usage: gen_icons.py <res-dir>
"""
import os
import struct
import sys
import zlib


def png_bytes(width, height, pixels):
    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    raw = bytearray()
    for y in range(height):
        raw.append(0)
        for x in range(width):
            raw.extend(pixels[y * width + x])
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b"")


def make_art():
    S = 32
    px = [[(0, 0, 0, 0) for _ in range(S)] for _ in range(S)]
    for y in range(S):
        for x in range(S):
            # Night-to-dusk gradient sky.
            t = y / (S - 1)
            r = int(14 + 46 * (1 - t) ** 2 + 30 * t)
            g = int(20 + 40 * (1 - t) ** 2 + 8 * t)
            b = int(52 + 70 * (1 - t) ** 2 + 14 * t)
            px[y][x] = (r, g, b, 255)

    def put(x, y, col):
        if 0 <= x < S and 0 <= y < S:
            px[y][x] = col

    # Stars.
    for sx, sy in [(3, 4), (7, 2), (12, 6), (2, 11), (10, 10), (15, 3)]:
        put(sx, sy, (236, 226, 200, 255))

    # Ringed jade moon (upper right).
    cx, cy, rad = 21.5, 10.0, 6.2
    for y in range(S):
        for x in range(S):
            dx = (x + 0.5) - cx
            dy = (y + 0.5) - cy
            # Tilted ring ellipse.
            rx = dx * 0.92 + dy * 0.18
            ry = dy * 2.55 - dx * 0.16
            rr = (rx * rx + ry * ry) ** 0.5
            if 8.8 < rr < 15.5 and (int(rr) % 3 != 0):
                shade = 0.55 + 0.45 * ((int(rr) % 2))
                px[y][x] = (int(214 * shade), int(150 * shade + 40), int(170 * shade + 30), 255)
            d2 = dx * dx + dy * dy
            if d2 <= rad * rad:
                lit = 1.0 - 0.25 * (dx + rad * 0.35) / (rad * 1.35)
                lit = max(0.62, min(1.0, lit))
                if 2.0 <= d2 <= 5.0 and (x + y) % 3 == 0:
                    lit *= 0.85
                px[y][x] = (int(232 * lit), int(214 * lit), int(180 * lit), 255)

    # Distant hills.
    for x in range(S):
        h = int(24 + 2.2 * ((x * 7) % 5 - 2) / 2.0)
        for y in range(h, S):
            c = int(24 + 10 * (y - h) / max(1, S - h))
            put(x, y, (c, c + 10, c + 22, 255))

    # Paper lantern with warm halo.
    lx, ly = 15.5, 19.0
    for y in range(S):
        for x in range(S):
            d = (((x + 0.5 - lx) ** 2 + (y + 0.5 - ly) ** 2) ** 0.5)
            if d < 12.0:
                a = (1.0 - d / 12.0) ** 2 * 0.55
                r0, g0, b0, _ = px[y][x]
                px[y][x] = (min(255, int(r0 + 190 * a)), min(255, int(g0 + 105 * a)), min(255, int(b0 + 30 * a)), 255)
    # Lantern body (rounded rectangle 9x11 at x=11..19, y=14..24).
    for y in range(13, 26):
        for x in range(11, 21):
            nx = (x + 0.5 - 15.5) / 5.2
            ny = (y + 0.5 - 19.0) / 6.2
            if nx * nx + ny * ny <= 1.0:
                rib = 0.82 + 0.18 * (1 if x % 2 == 0 else 0)
                warm = 1.0 - 0.35 * abs(nx)
                put(x, y, (int(250 * rib), int(128 * rib * warm + 44), int(56 * rib), 255))
    # Lantern caps + tassel.
    for x in range(13, 19):
        put(x, 12, (96, 58, 36, 255))
        put(x, 26, (96, 58, 36, 255))
    for y in range(26, 31):
        put(15, y, (226, 76, 62, 255))
        put(16, y, (243, 197, 107, 255) if y % 2 == 0 else (226, 76, 62, 255))

    # Soft rounded corners for an icon-like silhouette.
    for y in range(S):
        for x in range(S):
            if (x in (0, S - 1)) and (y in (0, S - 1)):
                px[y][x] = (0, 0, 0, 0)
    return px


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    res_dir = sys.argv[1]
    art = make_art()
    S = len(art)
    densities = {"mdpi": 48, "hdpi": 72, "xhdpi": 96, "xxhdpi": 144, "xxxhdpi": 192}
    for density, size in densities.items():
        out = [[None] * size for _ in range(size)]
        for y in range(size):
            sy = min(S - 1, y * S // size)
            for x in range(size):
                sx = min(S - 1, x * S // size)
                out[y][x] = art[sy][sx]
        flat = [p for row in out for p in row]
        d = os.path.join(res_dir, f"mipmap-{density}")
        os.makedirs(d, exist_ok=True)
        path = os.path.join(d, "ic_launcher.png")
        with open(path, "wb") as f:
            f.write(png_bytes(size, size, flat))
        print("wrote", path)


if __name__ == "__main__":
    main()
