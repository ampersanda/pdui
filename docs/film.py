#!/usr/bin/env python3
"""Record docs/films/sphere.mp4 and .gif from example/film.c on a real Playdate.

Usage: PLAYDATE_MCP="bb /path/to/playdate-device-mcp/server.bb" python3 docs/film.py

Needs ffmpeg, and everything that docs/capture.py needs. Build the film first:
  cmake -S . -B build-film -DPDUI_FILM=ON -DCMAKE_BUILD_TYPE=Release \\
    -DCMAKE_TOOLCHAIN_FILE=$PLAYDATE_SDK_PATH/C_API/buildsupport/arm.cmake
  cmake --build build-film
"""
import io
import os
import re
import subprocess
import tempfile
from pathlib import Path

from PIL import Image

from capture import GIF_FPS, ROOT, Playdate
from record import parse_tape

OUT = ROOT / "docs" / "films"
PDX = ROOT / "pdui_film_DEVICE.pdx"


def main():
    command = os.environ.get("PLAYDATE_MCP")

    if command is None or not PDX.exists():
        raise SystemExit(__doc__)
    source = (ROOT / "example" / "film.c").read_text()
    length, lead = (float(re.search(rf"#define {name} ([\d.]+)f", source).group(1))
                    for name in ("LENGTH", "LEAD"))
    playdate = Playdate(command)
    playdate.call("install_game", pdx_path=str(PDX))
    playdate.call("launch_game", path=f"/Games/{PDX.name}", listen_seconds=2)
    playdate.call("press_buttons", buttons=["b"], hold_ms=60, gap_ms=0)
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "film.png"
        playdate.call("record_screen", path=str(path), seconds=length + lead)
        recording = path.read_bytes()
    # The Playdate kept the sound of the same take, from 0 s into the film.
    said = playdate.call("send_message", message="tape", listen_seconds=60, until="tape end")
    sound = parse_tape("film", said)

    # The screen is empty until the film starts, so the first picture with
    # something on it is 0.5 s into the film.
    frames, ends, clock, first = [], [], 0.0, None
    with Image.open(io.BytesIO(recording)) as film:
        for i in range(film.n_frames):
            film.seek(i)
            frame = film.convert("L").convert("1", dither=Image.Dither.NONE)

            if first is None and i > 0 and frame.getextrema()[0] == 0:
                first = clock - 0.5
            clock += film.info.get("duration", 0) / 1000.0
            frames.append(frame)
            ends.append(clock)

    if first is None or first < 0 or clock - first < length - 0.6:
        raise SystemExit("the recording missed part of the film")
    picked, i = [], 0
    for k in range(round(length * GIF_FPS)):
        while i < len(frames) - 1 and ends[i] <= first + k / GIF_FPS:
            i += 1
        picked.append(frames[i])
    OUT.mkdir(exist_ok=True)
    picked[0].save(OUT / "sphere.gif", save_all=True, append_images=picked[1:], loop=0,
                   duration=1000 // GIF_FPS, optimize=True)
    with tempfile.NamedTemporaryFile() as tape:
        tape.write(sound)
        tape.flush()
        subprocess.run(
            ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "gray", "-s", "400x240",
             "-r", str(GIF_FPS), "-i", "-", "-f", "s16be", "-ar", "44100", "-ac", "1",
             "-i", tape.name, "-vf", "scale=1600:960:flags=neighbor", "-pix_fmt", "yuv420p",
             "-c:a", "aac", "-b:a", "128k", "-movflags", "+faststart", str(OUT / "sphere.mp4")],
            input=b"".join(frame.convert("L").tobytes() for frame in picked), check=True)


if __name__ == "__main__":
    main()
