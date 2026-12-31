"""mkmusic: DOOM's songs as the card's MP3s (D9, #14).

    python3 -I tools/mkmusic.py MKMUSIC WAD doom/sounds.c OUTDIR

For each song of id's S_music (doom/sounds.c) whose D_ lump the WAD has, MKMUSIC (tools/mkmusic/, built for the host)
renders one pass of it as DOS DOOM 1.9's DMX played it on an OPL3 card, in stereo, at twice its level (the owner,
2026-12-23, #14), and the LAME encoder (`lame`, on the build machine) makes OUTDIR/D_NAME.MP3 of it: joint stereo,
44,100 Hz, 128 kbit/s constant, with LAME's gapless header, so a song played again straight after itself has no gap.
Made from the WAD, so as private as it. The S_music entries the WAD hasn't (DOOM II's) are skipped and counted.
OUTDIR/SONGS lists the songs made, one a line: the Makefile puts those in DOOM.APP and no other MP3 OUTDIR may hold.
"""
import concurrent.futures
import os
import re
import shutil
import struct
import subprocess
import sys

LAME = ["lame", "--quiet", "-r", "-s", "44.1", "--bitwidth", "16", "--signed", "--little-endian",
        "-m", "j", "-b", "128", "--cbr"]


def lumps(wad):
    data = open(wad, "rb").read()
    kind, n, at = struct.unpack_from("<4sii", data, 0)
    if kind not in (b"IWAD", b"PWAD"):
        sys.exit(f"mkmusic: {wad} isn't a WAD")
    out = set()
    for i in range(n):
        name = struct.unpack_from("<ii8s", data, at + 16 * i)[2]
        out.add(name.rstrip(b"\0").decode("latin-1").upper())
    return out


def songs(sounds_c):
    """S_music's names in order, its dummy left out"""
    src = open(sounds_c, encoding="latin-1").read()
    table = src[src.index("musicinfo_t S_music[]"):]
    table = table[:table.index("};")]
    names = re.findall(r'\{\s*"(\w+)"\s*,', table)
    if not names:
        sys.exit(f"mkmusic: {sounds_c}: no S_music entries")
    return names


def render(mkmusic, wad, name, out):
    """one song: mkmusic's PCM straight into lame; its summary, or why not"""
    mk = subprocess.Popen([mkmusic, wad, name, "-", "--opl3", "--gain", "2"], stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE)
    lame = subprocess.run(LAME + ["-", out], stdin=mk.stdout, capture_output=True)
    mk.stdout.close()
    said = mk.stderr.read().decode("latin-1").strip()
    if mk.wait() != 0 or lame.returncode != 0:
        return False, f"{name}: {said} {lame.stderr.decode('latin-1').strip()}"
    return True, said


def main(argv):
    if len(argv) != 5:
        sys.exit(__doc__)
    mkmusic, wad, sounds_c, outdir = argv[1:]
    if shutil.which("lame") is None:
        sys.exit("mkmusic: the LAME encoder, lame, isn't on the PATH (docs/BUILD.md)")
    have = lumps(wad)
    names = songs(sounds_c)
    todo = [("D_" + n.upper()) for n in names if "D_" + n.upper() in have]
    if not todo:
        sys.exit(f"mkmusic: {wad} has none of S_music's songs")
    os.makedirs(outdir, exist_ok=True)
    # at most 12 encoders: a job on the runner is capped at 12 cores, though os.cpu_count() says the host's 24 (#94)
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(os.cpu_count() or 4, 12)) as pool:
        jobs = {n: pool.submit(render, mkmusic, wad, n, os.path.join(outdir, n + ".MP3")) for n in todo}
    bad = [jobs[n].result()[1] for n in todo if not jobs[n].result()[0]]
    if bad:
        sys.exit("mkmusic: " + "\nmkmusic: ".join(bad))
    with open(os.path.join(outdir, "SONGS"), "w") as f:
        f.write("".join(n + "\n" for n in todo))
    total = sum(os.path.getsize(os.path.join(outdir, n + ".MP3")) for n in todo)
    print(f"mkmusic: {len(todo)} songs, {total:,} bytes, in {outdir}; {len(names) - len(todo)} of S_music's "
          f"not in the WAD (DOOM II's)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
