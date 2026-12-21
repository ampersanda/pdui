#!/usr/bin/env python3
"""Capture docs/site/img/ from the widget catalog on a real Playdate.

Usage: PLAYDATE_MCP="bb /path/to/playdate-device-mcp/server.bb" python3 docs/capture.py [widget...]

With names, captures only those widgets and keeps the other images.

Needs Pillow, the playdate-device MCP server, and the Playdate on USB and
unlocked. Build the catalog first:
  cmake -S . -B build-catalog -DPDUI_CATALOG=ON -DCMAKE_BUILD_TYPE=Release \\
    -DCMAKE_TOOLCHAIN_FILE=$PLAYDATE_SDK_PATH/C_API/buildsupport/arm.cmake
  cmake --build build-catalog
"""
import base64
import io
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "site" / "img"
PDX = ROOT / "pdui_catalog_DEVICE.pdx"
GIF_FPS = 25


class Playdate:
    """A minimal MCP client over stdio."""

    def __init__(self, command):
        # Keeps the Mac awake while this script runs. The games keep the Playdate awake.
        subprocess.Popen(["caffeinate", "-i", "-w", str(os.getpid())])
        self.server = subprocess.Popen(
            shlex.split(command), stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.id = 0
        self.request("initialize", {"protocolVersion": "2024-11-05", "capabilities": {},
                                    "clientInfo": {"name": "pdui-capture", "version": "1"}})
        self.send({"jsonrpc": "2.0", "method": "notifications/initialized"})

    def send(self, message):
        self.server.stdin.write(json.dumps(message) + "\n")
        self.server.stdin.flush()

    def request(self, method, params):
        self.id += 1
        self.send({"jsonrpc": "2.0", "id": self.id, "method": method, "params": params})
        for line in self.server.stdout:
            reply = json.loads(line)

            if reply.get("id") == self.id:
                return reply
        raise SystemExit("the MCP server closed")

    def call(self, tool, **arguments):
        """Returns the tool's text, or its image as bytes."""
        reply = self.request("tools/call", {"name": tool, "arguments": arguments})
        result = reply.get("result", {})

        if "error" in reply or result.get("isError"):
            raise SystemExit(f"{tool}: {reply.get('error') or result['content'][0]['text']}")
        content = result["content"][0]

        if content["type"] == "image":
            return base64.b64decode(content["data"])

        return content["text"]


def catalog_entries():
    """[(widget, seconds)] from the table in example/catalog.c. 0 is a still, and
    negative has nothing to show without a server."""
    text = (ROOT / "example" / "catalog.c").read_text()

    return [(name, float(seconds))
            for name, seconds in re.findall(r'\{ "(pdui_\w+)", \w+, (-?[\d.]+)f? \}', text)]


def to_gif(recording, seconds, path):
    """Resamples an animated PNG to a 2-colour GIF of `seconds`, and saves its
    first frame as a PNG next to it, for people who prefer reduced motion."""
    frames, ends, clock = [], [], 0.0
    with Image.open(io.BytesIO(recording)) as source:
        for i in range(getattr(source, "n_frames", 1)):
            source.seek(i)
            clock += source.info.get("duration", 0) / 1000.0
            frames.append(source.convert("L").convert("1", dither=Image.Dither.NONE))
            ends.append(clock)
    picked, i = [], 0
    for k in range(round(seconds * GIF_FPS)):
        while i < len(frames) - 1 and ends[i] <= k / GIF_FPS:
            i += 1
        picked.append(frames[i])
    picked[0].save(path.with_suffix(".png"))
    picked[0].save(path, save_all=True, append_images=picked[1:], loop=0,
                   duration=1000 // GIF_FPS, optimize=True)


def main():
    command = os.environ.get("PLAYDATE_MCP")

    if command is None or not PDX.exists():
        raise SystemExit(__doc__)
    entries = catalog_entries()
    wanted = set(sys.argv[1:]) or {name for name, _ in entries}
    unknown = wanted - {name for name, _ in entries}

    if unknown:
        raise SystemExit(f"not in example/catalog.c: {', '.join(sorted(unknown))}")
    playdate = Playdate(command)
    playdate.call("install_game", pdx_path=str(PDX))
    playdate.call("launch_game", path=f"/Games/{PDX.name}", listen_seconds=2)
    OUT.mkdir(parents=True, exist_ok=True)
    for old in OUT.iterdir():
        if old.stem not in dict(entries):
            old.unlink()
    for i, (name, seconds) in enumerate(entries):
        if i > 0:
            said = playdate.call("press_buttons", buttons=["right"], hold_ms=60, gap_ms=0)

            if f" {name} " not in said:
                raise SystemExit(f"expected {name}, but the catalog shows: {said}")

        if name not in wanted or seconds < 0:
            continue
        time.sleep(15.0 if name == "pdui_fetch" else 1.0)  # Wi-Fi is slow to connect

        if seconds == 0:
            (OUT / f"{name}.png").write_bytes(playdate.call("screenshot"))
            (OUT / f"{name}.gif").unlink(missing_ok=True)  # was animated before
        else:
            with tempfile.TemporaryDirectory() as folder:
                path = Path(folder) / f"{name}.png"
                playdate.call("record_screen", path=str(path), seconds=seconds)
                to_gif(path.read_bytes(), seconds, OUT / f"{name}.gif")
        print(name, file=sys.stderr)


if __name__ == "__main__":
    main()
