"""animcount: the animations P_InitPicAnims set up, against what id's table and the WAD give (#61).

    python3 -I tools/animcount.py P_SPEC.C LOG WAD...

P_InitPicAnims walks id's animdefs table (doom/p_spec.c) to its end, a -1 in istexture, and sets up each animation
the WADs have: a texture's when its start is in a TEXTURE1 or TEXTURE2 lump, a flat's when its start is a lump. LOG
is DOOM's output with -ooanims, whose "ooanims N" line says how many it set up.

The count expected is derived here, from every entry of the table's initialiser, whatever stands between them, and
from the WADs' directories and texture lumps. So a table cut short (an end put early, or an istexture that can't
hold -1, as a _Bool can't, which ends the walk at the first texture) fails, and so does a count of 0.
"""
import re
import struct
import sys


def table(path):
    """Every entry of animdefs' initialiser: (istexture, endname, startname)"""
    src = open(path, encoding="latin-1").read()
    m = re.search(r"animdef_t\s+animdefs\[\]\s*=\s*\{(.*?)\n\};", src, re.S)
    if not m:
        raise SystemExit("animcount: no animdefs table in %s" % path)
    body = re.sub(r"/\*.*?\*/|//[^\n]*", "", m.group(1), flags=re.S)
    return [(t == "true", e, s) for t, e, s in re.findall(r'\{\s*(true|false)\s*,\s*"([^"]+)"\s*,\s*"([^"]+)"', body)]


def wad(path, lumps, textures):
    """Adds the WAD's lump names to lumps, and its TEXTURE1 and TEXTURE2 textures' names to textures"""
    data = open(path, "rb").read()
    ident, n, at = struct.unpack_from("<4sii", data, 0)
    if ident not in (b"IWAD", b"PWAD"):
        raise SystemExit("animcount: %s is not a WAD" % path)
    for i in range(n):
        pos, size, name = struct.unpack_from("<ii8s", data, at + 16 * i)
        name = name.split(b"\0")[0].decode("latin-1").upper()
        lumps.add(name)
        if name in ("TEXTURE1", "TEXTURE2"):
            count = struct.unpack_from("<i", data, pos)[0]
            for k in range(count):
                off = struct.unpack_from("<i", data, pos + 4 + 4 * k)[0]
                textures.add(data[pos + off:pos + off + 8].split(b"\0")[0].decode("latin-1").upper())


def main(argv):
    if len(argv) < 4:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    entries = table(argv[1])
    lumps, textures = set(), set()
    for w in argv[3:]:
        wad(w, lumps, textures)
    expected = sum(1 for t, _, start in entries if start.upper() in (textures if t else lumps))
    got = re.findall(r"^ooanims (\d+)$", open(argv[2], encoding="latin-1").read(), re.M)
    if len(got) != 1:
        print("animcount: %s has %d ooanims lines, not 1" % (argv[2], len(got)))
        return 1
    n = int(got[0])
    print("animcount: %d set up; the table has %d entries, %d of them in the WADs" % (n, len(entries), expected))
    if n == 0 or expected == 0 or n != expected:
        print("animcount: FAILED: %d animations set up, where the table and the WADs give %d" % (n, expected))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
