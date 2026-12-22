"""mkpages: the WAD's full-screen pictures, each as the screen's raw bytes, for the card to load (D5, #10).

    python3 -I tools/mkpages.py WAD OUTDIR NAME...

For each NAME the WAD has, OUTDIR/NAME.PG: the picture drawn at 0,0 on a 320 x 200 screen, 64,000 palette indexes
row by row, as V_DrawPatch would leave it. DOOM on the card loads it straight into its screen's surface with
VID_FLOAD (src/oo2/i_video.c), so the page never passes through program RAM (the owner, 2026-12-18, #7). A NAME the
WAD hasn't is left out (DOOM II's, Ultimate DOOM's): DOOM then decodes from the WAD, as it does without the file.
Any other .PG file in OUTDIR is deleted first.

A page must be a 320 x 200 patch at 0,0 whose every column is opaque from top to bottom, as V_DecodePage requires
too; anything else stops this with an error. These files are made from the WAD: they are never committed or
published (CLAUDE.md).
"""
import os
import struct
import sys

W, H = 320, 200


def lumps(wad):
    data = open(wad, "rb").read()
    kind, n, at = struct.unpack_from("<4sii", data, 0)
    if kind not in (b"IWAD", b"PWAD"):
        sys.exit(f"mkpages: {wad} isn't a WAD")
    out = {}
    for i in range(n):
        pos, size, name = struct.unpack_from("<ii8s", data, at + 16 * i)
        out[name.rstrip(b"\0").decode("latin-1").upper()] = data[pos:pos + size]
    return out


def decode(name, lump):
    width, height, left, top = struct.unpack_from("<hhhh", lump, 0)
    if (width, height, left, top) != (W, H, 0, 0):
        sys.exit(f"mkpages: {name} isn't a {W}x{H} page at 0,0")
    page = bytearray(W * H)
    for x in range(W):
        (o,) = struct.unpack_from("<i", lump, 8 + 4 * x)
        rows = 0
        while lump[o] != 0xFF:
            top, n = lump[o], lump[o + 1]
            if top != rows or rows + n > H:
                sys.exit(f"mkpages: {name}'s column {x} isn't opaque")
            for k in range(n):
                page[(rows + k) * W + x] = lump[o + 3 + k]
            rows += n
            o += n + 4
        if rows != H:
            sys.exit(f"mkpages: {name}'s column {x} isn't opaque")
    return bytes(page)


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    wad, outdir, names = argv[0], argv[1], argv[2:]
    found = lumps(wad)
    os.makedirs(outdir, exist_ok=True)
    for f in os.listdir(outdir):	# a page made from another WAD, or no longer named, isn't bundled (D5's review, F5)
        if f.endswith(".PG"):
            os.remove(os.path.join(outdir, f))
    made = []
    for name in names:
        if name in found:
            open(os.path.join(outdir, name + ".PG"), "wb").write(decode(name, found[name]))
            made.append(name)
    if not made:
        sys.exit(f"mkpages: none of {' '.join(names)} in {wad}")
    print(f"mkpages: {len(made)} pages: {' '.join(made)}")


main(sys.argv[1:])
