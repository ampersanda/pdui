#!/usr/bin/env python3
"""Record docs/site/audio/ from the sound samples (example/sounds.c) on a real Playdate.

Usage: PLAYDATE_MCP="bb /path/to/playdate-device-mcp/server.bb" python3 docs/record.py [function...]

With names, records only those functions. Needs ffmpeg, and everything that
docs/capture.py needs, with the catalog built the same way.
"""
import os
import re
import subprocess
import sys

from capture import PDX, ROOT, Playdate

OUT = ROOT / "docs" / "site" / "audio"


def sound_entries():
    """{function: seconds} from the table in example/sounds.c."""
    text = (ROOT / "example" / "sounds.c").read_text()

    return {name: float(seconds)
            for name, seconds in re.findall(r'\{ "(pdui_\w+)", \w+, ([\d.]+)f? \}', text)}


def parse_tape(name, said):
    """The recording as 16-bit big-endian PCM. Stops if any part went missing."""
    pcm = b""
    for end, data in re.findall(r"tape (\d+) ([0-9a-f]+)", said):
        pcm += bytes.fromhex(data)

        if len(pcm) != int(end) * 2:
            raise SystemExit(f"{name}: lost part of the recording near sample {end}")

    if f"tape end {len(pcm) // 2}" not in said or not any(pcm):
        raise SystemExit(f"{name}: the recording is silent or incomplete")

    return pcm


def main():
    command = os.environ.get("PLAYDATE_MCP")

    if command is None or not PDX.exists():
        raise SystemExit(__doc__)
    entries = sound_entries()
    wanted = sys.argv[1:] or list(entries)
    unknown = set(wanted) - set(entries)

    if unknown:
        raise SystemExit(f"not in example/sounds.c: {', '.join(sorted(unknown))}")
    playdate = Playdate(command)
    playdate.call("install_game", pdx_path=str(PDX))
    playdate.call("launch_game", path=f"/Games/{PDX.name}", listen_seconds=2)
    OUT.mkdir(parents=True, exist_ok=True)
    for name in wanted:
        # The Playdate needs a few seconds after the sound to send the recording.
        said = playdate.call("send_message", message=name, listen_seconds=entries[name] + 15,
                             until="tape end")
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "s16be", "-ar", "44100", "-ac", "1",
                        "-i", "-", "-b:a", "96k", str(OUT / f"{name}.mp3")],
                       input=parse_tape(name, said), check=True)
        print(name, file=sys.stderr)


if __name__ == "__main__":
    main()
