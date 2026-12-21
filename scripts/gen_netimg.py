#!/usr/bin/env python3
"""Generate a demo image in the P1B raw 1-bit format netimg.c consumes.

Format: 'P' '1' 'B' 0x00, uint16 LE width, uint16 LE height, then rows
packed MSB-first, 1 = white, rowbytes = (width + 7) // 8.

The image is a Floyd-Steinberg-dithered radial gradient with a ring, so it
reads unmistakably as "a real image" on the 1-bit screen. Stdlib only.

Usage: python3 scripts/gen_netimg.py [out.p1b] [width] [height]
"""

import math
import struct
import sys


def make_gray(w: int, h: int) -> list[list[float]]:
    """Radial gradient (bright center) with a dark ring, values 0..1."""
    cx, cy = w / 2, h / 2
    rmax = math.hypot(cx, cy)
    px = []
    for y in range(h):
        row = []
        for x in range(w):
            r = math.hypot(x - cx, y - cy) / rmax
            v = 1.0 - r * 1.1  # bright center falling off
            ring = math.exp(-((r - 0.55) ** 2) / 0.002)  # dark ring at r=0.55
            v = max(0.0, min(1.0, v - 0.85 * ring))
            row.append(v)
        px.append(row)

    return px


def floyd_steinberg(px: list[list[float]]) -> list[list[int]]:
    h, w = len(px), len(px[0])
    out = [[0] * w for _ in range(h)]
    err = [row[:] for row in px]
    for y in range(h):
        for x in range(w):
            old = err[y][x]
            new = 1 if old >= 0.5 else 0
            out[y][x] = new
            e = old - new

            if x + 1 < w:
                err[y][x + 1] += e * 7 / 16

            if y + 1 < h:
                if x > 0:
                    err[y + 1][x - 1] += e * 3 / 16
                err[y + 1][x] += e * 5 / 16

                if x + 1 < w:
                    err[y + 1][x + 1] += e * 1 / 16

    return out


def pack_p1b(bits: list[list[int]]) -> bytes:
    h, w = len(bits), len(bits[0])
    rowbytes = (w + 7) // 8
    body = bytearray()
    for row in bits:
        packed = bytearray(rowbytes)
        for x, bit in enumerate(row):
            if bit:  # 1 = white, MSB first
                packed[x // 8] |= 0x80 >> (x % 8)
        body += packed

    return b"P1B\x00" + struct.pack("<HH", w, h) + bytes(body)


def main() -> None:
    out = sys.argv[1] if len(sys.argv) > 1 else "netimg.p1b"
    w = int(sys.argv[2]) if len(sys.argv) > 2 else 160
    h = int(sys.argv[3]) if len(sys.argv) > 3 else 80
    data = pack_p1b(floyd_steinberg(make_gray(w, h)))
    with open(out, "wb") as f:
        f.write(data)
    print(f"wrote {out}: {w}x{h}, {len(data)} bytes")


if __name__ == "__main__":
    main()
