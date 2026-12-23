"""mksfx: DOOM's sound effects as one bank file for the sound card (D8, #13).

    python3 -I tools/mksfx.py WAD doom/sounds.c OUT

OUT holds every sample the effects of id's S_sfx (doom/sounds.c) play, each the raw unsigned 8-bit samples of its
DMX lump (the 8-byte header and the 16 padding bytes at each end stripped), as the card's SAMPLE_LOAD takes them.
src/oo2/i_sound.c loads each with SND_FLOAD straight from the file, so no sample passes through program RAM, and
defines effect n, S_sfx[n], on its sample. A linked effect (chgun) plays its link's sample, as id's i_sound.c did.

The file, little-endian:
    +0   "OOSFX1\\0\\0"
    +8   u16 the samples, S; u16 the effects, E
    +12  S samples, 12 bytes each: u16 the rate to load at (Hz), u16 0, u32 its data's offset in the file, u32 bytes
    then E effects, 4 bytes each: u16 the effect (S_sfx's index), u16 its sample (0 to S-1)
    then the samples' data

A sample over the card's 32 KB playback limit (requirements.md, A3) is resampled down to 10,000 Hz, linearly, so it
keeps its length in time (the owner, 2026-12-22, #13): DSSPIDTH, 33,840 bytes at 11,025 Hz, is 30,693 at 10,000.
An effect whose lump the WAD hasn't (DOOM II's) is left out, and listed. The file is made from the WAD, so it is as
private as the WAD: never committed or published (CLAUDE.md).
"""
import re
import struct
import sys

LIMIT = 32768
SLOWRATE = 10000


def lumps(wad):
    data = open(wad, "rb").read()
    kind, n, at = struct.unpack_from("<4sii", data, 0)
    if kind not in (b"IWAD", b"PWAD"):
        sys.exit(f"mksfx: {wad} isn't a WAD")
    out = {}
    for i in range(n):
        pos, size, name = struct.unpack_from("<ii8s", data, at + 16 * i)
        out[name.rstrip(b"\0").decode("latin-1").upper()] = data[pos:pos + size]
    return out


def effects(sounds_c):
    """S_sfx's entries in order: (name, the index of its link or None)"""
    src = open(sounds_c, encoding="latin-1").read()
    table = src[src.index("sfxinfo_t S_sfx[]"):]
    table = table[:table.index("};")]
    rows = re.findall(r'\{\s*"(\w+)"\s*,\s*\w+\s*,\s*-?\d+\s*,\s*(0|&S_sfx\[sfx_(\w+)\])', table)
    names = [r[0] for r in rows]
    out = []
    for name, link, target in rows:
        out.append((name, names.index(target) if link != "0" else None))
    if not out or out[0][0] != "none":
        sys.exit(f"mksfx: {sounds_c}: S_sfx doesn't start with its dummy, none")
    return out


def dmx(name, lump):
    """A DMX lump's rate and samples"""
    if len(lump) < 8 + 32:
        sys.exit(f"mksfx: DS{name.upper()} is {len(lump)} bytes, too short for a DMX sound")
    fmt, rate, n = struct.unpack_from("<HHI", lump, 0)
    if fmt != 3 or n < 32 or 8 + n > len(lump):
        sys.exit(f"mksfx: DS{name.upper()} isn't a DMX sound (format {fmt}, {n} samples in {len(lump)} bytes)")
    return rate, lump[8 + 16:8 + n - 16]


def resample(pcm, rate, to):
    """pcm from rate to to Hz, linearly, in integers so every host makes the same bytes"""
    n = len(pcm) * to // rate
    out = bytearray(n)
    for i in range(n):
        num = i * rate                  # the source position, i * rate / to, as a whole and a fraction of to
        j, f = divmod(num, to)
        a = pcm[j]
        b = pcm[j + 1] if j + 1 < len(pcm) else a
        out[i] = (a * (to - f) + b * f + to // 2) // to
    return bytes(out)


def main(argv):
    if len(argv) != 4:
        sys.exit(__doc__)
    wad, sounds_c, outpath = argv[1:]
    have = lumps(wad)
    fx = effects(sounds_c)
    samples = []                        # (rate, bytes)
    of = {}                             # S_sfx index: its sample
    missing = []
    for i, (name, link) in enumerate(fx):
        if i == 0 or link is not None:
            continue
        lump = have.get("DS" + name.upper())
        if lump is None:
            missing.append(name)
            continue
        rate, pcm = dmx(name, lump)
        if len(pcm) > LIMIT:
            was = len(pcm)
            pcm = resample(pcm, rate, SLOWRATE)
            print(f"mksfx: DS{name.upper()}: {was} bytes at {rate} Hz, resampled to {len(pcm)} at {SLOWRATE}")
            rate = SLOWRATE
            if len(pcm) > LIMIT:
                sys.exit(f"mksfx: DS{name.upper()} is still over {LIMIT} bytes at {SLOWRATE} Hz")
        if not pcm:
            sys.exit(f"mksfx: DS{name.upper()} has no samples")
        of[i] = len(samples)
        samples.append((rate, pcm))
    for i, (name, link) in enumerate(fx):
        if link is not None and link in of:
            of[i] = of[link]
    if not samples:
        sys.exit(f"mksfx: {wad} has none of S_sfx's sounds")

    head = 12 + 12 * len(samples) + 4 * len(of)
    at = head
    table = b""
    for rate, pcm in samples:
        table += struct.pack("<HHII", rate, 0, at, len(pcm))
        at += len(pcm)
    for i in sorted(of):
        table += struct.pack("<HH", i, of[i])
    out = b"OOSFX1\0\0" + struct.pack("<HH", len(samples), len(of)) + table + b"".join(p for _, p in samples)
    if len(out) != at:
        sys.exit("mksfx: the file's layout doesn't add up")
    with open(outpath, "wb") as f:
        f.write(out)
    print(f"mksfx: {len(of)} effects on {len(samples)} samples, {len(out)} bytes; "
          f"{len(missing)} not in the WAD: {' '.join(missing) or 'none'}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
