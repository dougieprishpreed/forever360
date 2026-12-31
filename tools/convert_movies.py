"""forever360: Katamari Forever's movies converted for the console (game data, never committed).

The disc's movies are PAMF: MPEG-2 video at 1920x1088, 32 Mbit/s, and ATRAC3plus 5.1. Neither decodes in real time
on Xenon. Each becomes, beside where it was:
  <name>.mpg   MPEG-1 video at 960x544 and MP2 stereo at 48 kHz, an MPEG-1 program stream, which cellSail decodes
               with pl_mpeg (deps/ps3recomp/libs/codec/cellSail.c)
  <name>.pam   the PAMF header alone (its first sectors), which the game reads through cellPamf to count streams
About 400 MB for the 16 movies (OPENING and the 15 of Movie/OsEn), from 3.3 GB. The other languages' folders (OsFr,
OsIt, OsSp) hold the same 15 with their own subtitles in the picture, and convert the same way.

    python tools/convert_movies.py <game folder holding PS3_GAME> <out folder> [--width 960 --height 544]
Needs FFmpeg (ffmpeg on PATH) and tools/pam_audio.py. tools/convert360/360convert.py calls convert_movie itself.
"""
import argparse
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pam_audio  # noqa: E402


def convert_movie(pam, dst, ffmpeg, width=960, height=544, vbitrate="4M", log=None):
    """The movie pam (a path) as dst (.pam: its header alone) and the .mpg beside it. The .mpg gets its name only once
    it is whole. Returns the sizes in and out, in bytes."""
    pam, dst = Path(pam), Path(dst)
    dst.parent.mkdir(parents=True, exist_ok=True)
    with open(pam, "rb") as f:
        first = f.read(2048)
        if first[:4] != b"PAMF":
            raise RuntimeError("%s is not a PAMF movie" % pam)
        header = max(struct.unpack_from(">I", first, 8)[0], 1) * 2048
        f.seek(0)
        head = f.read(header)
    oma, part, mpg = dst.with_suffix(".oma"), dst.with_suffix(".part"), dst.with_suffix(".mpg")
    try:
        pam_audio.to_oma(pam, oma)
        subprocess.run([str(ffmpeg), "-hide_banner", "-loglevel", "error", "-nostdin", "-y",
                        "-f", "mpeg", "-i", str(pam), "-i", str(oma), "-map", "0:v:0", "-map", "1:a:0",
                        "-vf", f"scale={width}:{height}:flags=bicubic",
                        "-c:v", "mpeg1video", "-b:v", vbitrate, "-maxrate", "6M", "-bufsize", "2M", "-g", "15",
                        "-c:a", "mp2", "-ac", "2", "-ar", "48000", "-b:a", "224k", "-f", "mpeg", str(part)],
                       check=True, stdout=log, stderr=log)
        dst.write_bytes(head)
        os.replace(part, mpg)
    finally:
        for p in (oma, part):
            if p.exists():
                p.unlink()
    return pam.stat().st_size, mpg.stat().st_size + header


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", type=Path)
    ap.add_argument("out", type=Path)
    ap.add_argument("--width", type=int, default=960)
    ap.add_argument("--height", type=int, default=544)
    ap.add_argument("--vbitrate", default="4M")
    args = ap.parse_args()
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        sys.exit("ffmpeg isn't on PATH")
    movies = sorted((args.game / "PS3_GAME/USRDIR/Movie").rglob("*.pam"))
    total_in = total_out = 0
    for pam in movies:
        rel = pam.relative_to(args.game)
        a, b = convert_movie(pam, args.out / rel, ffmpeg, args.width, args.height, args.vbitrate)
        total_in += a
        total_out += b
        print(f"{rel}: {a >> 20} MB -> {b >> 20} MB", flush=True)
    print(f"{len(movies)} movies: {total_in >> 20} MB -> {total_out >> 20} MB")


if __name__ == "__main__":
    main()
