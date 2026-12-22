#!/usr/bin/env python3
"""Make the docs pictures or the film in the Playdate Simulator, when no Playdate
is connected. Same files, size and frame rate as docs/capture.py and
docs/film.py, but drawn by the Simulator, and the film sound is the Simulator's.

Usage: python3 docs/sim_capture.py widget... | film

Build first, with the frame dump on (a Simulator build, not the device one):
  cmake -S . -B build-dump -DPDUI_CATALOG=ON -DPDUI_DUMP=ON   (or -DPDUI_FILM=ON)
  cmake --build build-dump
"""
import os
import re
import struct
import subprocess
import sys
import time
from pathlib import Path

from PIL import Image, ImageChops

from capture import GIF_FPS, OUT, ROOT, catalog_entries

SDK = Path(os.environ.get("PLAYDATE_SDK_PATH", Path.home() / "Developer" / "PlaydateSDK"))
SIMULATOR = SDK / "bin" / "Playdate Simulator.app" / "Contents" / "MacOS" / "Playdate Simulator"
FRAME = 4 + 52 * 240  # the time, then the screen


def run(pdx, wanted):
    """Runs the game in the Simulator until it writes "done". Returns its Data folder."""
    bundle = re.search(r"bundleID=(.+)", (pdx / "pdxinfo").read_text()).group(1).strip()
    data = SDK / "Disk" / "Data" / bundle
    data.mkdir(parents=True, exist_ok=True)
    for old in ["done", "film", "tape", *wanted]:  # only the dump's own files
        (data / old).unlink(missing_ok=True)
    (data / "wanted").write_text(" ".join(wanted))
    simulator = subprocess.Popen([str(SIMULATOR), str(pdx)])
    try:
        deadline = time.time() + 600
        while not (data / "done").exists():
            if time.time() > deadline or simulator.poll() is not None:
                raise SystemExit("the Simulator stopped before the dump was done")
            time.sleep(1)
    finally:
        simulator.kill()  # the Simulator ignores SIGTERM
        simulator.wait()

    return data


def frames(path):
    """[(time, 400 x 240 picture)] from a dump."""
    raw = path.read_bytes()
    result = []
    for at in range(0, len(raw) - FRAME + 1, FRAME):
        t = struct.unpack("<f", raw[at:at + 4])[0]
        image = Image.frombytes("1", (416, 240), raw[at + 4:at + FRAME]).crop((0, 0, 400, 240))
        result.append((t, image))

    return result


def pick(shots, start, count):
    """The picture showing at each 1/GIF_FPS step from `start`."""
    picked, i = [], 0
    for k in range(count):
        while i < len(shots) - 1 and shots[i + 1][0] <= start + k / GIF_FPS + 1e-4:
            i += 1
        picked.append(shots[i][1])

    return picked


def start(shots, old):
    """docs/capture.py starts about a second in, but the Playdate drifts. Starts
    at the frame closest to the picture it replaces, within the first 1.5 s."""
    if not old.exists():
        return 1.0
    before = Image.open(old).convert("1")

    def differs(shot):
        return ImageChops.difference(before, shot[1]).histogram()[255]

    return min((shot for shot in shots if shot[0] <= 1.5), key=differs)[0]


def save_gif(picked, path):
    picked[0].save(path, save_all=True, append_images=picked[1:], loop=0,
                   duration=1000 // GIF_FPS, optimize=True)


def catalog(wanted):
    seconds = dict(catalog_entries())
    unknown = set(wanted) - set(seconds)

    if unknown:
        raise SystemExit(f"not in example/catalog.c: {', '.join(sorted(unknown))}")
    data = run(ROOT / "pdui_catalog.pdx", wanted)
    for name in wanted:
        shots = frames(data / name)
        picked = pick(shots, start(shots, OUT / f"{name}.png"), max(1, round(seconds[name] * GIF_FPS)))
        picked[0].save(OUT / f"{name}.png")

        if seconds[name] > 0:
            save_gif(picked, OUT / f"{name}.gif")
        print(name, file=sys.stderr)


def film():
    source = (ROOT / "example" / "film.c").read_text()
    length = float(re.search(r"#define LENGTH ([\d.]+)f", source).group(1))
    data = run(ROOT / "pdui_film.pdx", [])
    picked = pick(frames(data / "film"), 0.0, round(length * GIF_FPS))
    out = ROOT / "docs" / "films"
    save_gif(picked, out / "sphere.gif")
    raw = (data / "tape").read_bytes()
    sound = struct.pack(f">{len(raw) // 2}h", *struct.unpack(f"<{len(raw) // 2}h", raw))
    tape = out / ".tape.raw"
    tape.write_bytes(sound)
    try:
        subprocess.run(
            ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "gray", "-s", "400x240",
             "-r", str(GIF_FPS), "-i", "-", "-f", "s16be", "-ar", "44100", "-ac", "1",
             "-i", str(tape), "-vf", "scale=1600:960:flags=neighbor", "-pix_fmt", "yuv420p",
             "-c:a", "aac", "-b:a", "128k", "-movflags", "+faststart", str(out / "sphere.mp4")],
            input=b"".join(frame.convert("L").tobytes() for frame in picked), check=True)
    finally:
        tape.unlink()


if __name__ == "__main__":
    if not sys.argv[1:]:
        raise SystemExit(__doc__)

    if sys.argv[1:] == ["film"]:
        film()
    else:
        catalog(sys.argv[1:])
