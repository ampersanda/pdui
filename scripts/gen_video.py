#!/usr/bin/env python3
"""Generate Source/clip.pdv, the video of the widget catalog: a bouncing ball.

Usage: python3 scripts/gen_video.py
"""
import math
import struct
import zlib
from pathlib import Path

WIDTH, HEIGHT, FRAMES, FPS, RADIUS = 160, 96, 40, 20.0, 12

packed = []
for f in range(FRAMES):
    phase = f / FRAMES
    cx = WIDTH / 2 + (WIDTH / 2 - RADIUS - 4) * math.cos(2 * math.pi * phase)
    cy = HEIGHT - RADIUS - 4 - (HEIGHT - 2 * RADIUS - 8) * abs(math.sin(4 * math.pi * phase))
    rows = bytearray()
    for y in range(HEIGHT):
        bits = 0
        for x in range(WIDTH):
            edge = x in (0, WIDTH - 1) or y in (0, HEIGHT - 1)
            ball = math.hypot(x - cx, y - cy) < RADIUS
            bits = bits << 1 | (not (edge or ball))  # 1 = white
        rows += bits.to_bytes(WIDTH // 8, "big")
    packed.append(zlib.compress(bytes(rows), 9))

# The table holds each frame's offset << 2 | type. 1 is a whole frame, 0 the end.
offsets = [sum(map(len, packed[:i])) for i in range(FRAMES + 1)]
table = [offset << 2 | (i < FRAMES) for i, offset in enumerate(offsets)]
out = Path(__file__).resolve().parent.parent / "Source" / "clip.pdv"
out.write_bytes(b"Playdate VID" + struct.pack("<IHHfHH", 0, FRAMES, 0, FPS, WIDTH, HEIGHT)
                + struct.pack(f"<{FRAMES + 1}I", *table) + b"".join(packed))
print(out, out.stat().st_size, "bytes")
