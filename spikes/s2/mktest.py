"""mktest: writes s2.test, S2's oo2-test script, with the colours s2test.c's patterns should show.

    python3 -I spikes/s2/mktest.py OUT

Pixel (x, y) of pattern k is palette index (3x + k + t) & 255, where t = ((37x & 127) + y * step) & 127, the texel
a column starting at texel 37x & 127 reaches, stepping 1.5 + (x >> 4) / 64 a row: rows 128 apart differ, and so do
columns 256 apart. Index i is colour 0x0RGB with
R = i >> 4, G = i & 15, B = 5 (s2test.c). The tile layer is 320 x 240 doubled, so pixel (x, y) shows at (2x, 2y) to
(2x + 1, 2y + 1) of the 640 x 480 screen; each sample is checked at one of those corners, in turn.

Every one of the 300 tiles is sampled at two pixels, chosen so that no other tile, and no blank one, shows the same
two colours there. So a map entry naming any wrong tile fails, and so does a tile that wasn't drawn: no sample expects
index 0, which is what a cleared tile shows. This refuses to write a script it can't make that way, and one whose
patterns A and B look the same, which would prove nothing about the flip.
"""
import sys

PAT_A, PAT_B = 0, 101
TX, TY = 20, 15


def index(x, y, k):
    t = (((((37 * x) & 127) << 16) + y * (0x18000 + ((x >> 4) << 10))) >> 16) & 127
    return (3 * x + k + t) & 255


def colour(i):
    return "%X%X5" % (i >> 4, i & 15)


def tile(tx, ty, k, px, py):
    return index(16 * tx + px, 16 * ty + py, k)


def samples(k):
    """Two pixels in each tile, (px, py) within it, telling it from every other tile and from a blank one."""
    tiles = [(tx, ty) for ty in range(TY) for tx in range(TX)]
    spots = [(px, py) for py in range(16) for px in range(16)]
    picked = {}
    for n, t in enumerate(tiles):
        start = (n * 37) % 256                      # start somewhere different in each tile
        order = spots[start:] + spots[:start]
        for a in range(len(order)):
            p, q = order[a], order[(a + 101) % 256]
            mine = (tile(*t, k, *p), tile(*t, k, *q))
            if 0 in mine:
                continue
            if all((tile(*u, k, *p), tile(*u, k, *q)) != mine for u in tiles if u != t):
                picked[t] = (p, q)
                break
        else:
            raise SystemExit("mktest: no two pixels tell tile %r apart from the rest" % (t,))
    return picked


def checks(k):
    lines = []
    for n, ((tx, ty), pts) in enumerate(sorted(samples(k).items())):
        for m, (px, py) in enumerate(pts):
            x, y = 16 * tx + px, 16 * ty + py
            d = (n + m) & 1
            lines.append("pixel %d %d %s" % (2 * x + d, 2 * y + d, colour(index(x, y, k))))
    if len({l.split()[3] for l in lines}) < 2:
        raise SystemExit("mktest: every sample is one colour: the test would prove nothing")
    return lines


def main(argv):
    if len(argv) != 2:
        print("usage: mktest.py OUT", file=sys.stderr)
        return 2
    if all(index(x, y, PAT_A) == index(x, y, PAT_B) for x in range(320) for y in range(240)):
        raise SystemExit("mktest: patterns A and B look the same: the flip would prove nothing")
    a, b = checks(PAT_A), checks(PAT_B)
    if set(a) == set(b):
        raise SystemExit("mktest: A's samples would pass on B: the flip would prove nothing")
    out = ["# S2: made by mktest.py; the colours are s2test.c's patterns.", "fail s2: FAIL", "wait SYSTEM:/> ",
           "usb S2TEST\\r", "wait s2: A shown", "sleep 100"] + a + [
           "type x", "wait s2: B shown", "sleep 100"] + b + ["type x", "wait s2: done", "wait SYSTEM:/> "]
    with open(argv[1], "w") as f:
        f.write("\n".join(out) + "\n")
    print("mktest: %d pixel checks, two in each of %d tiles a pattern" % (len(a) + len(b), TX * TY))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
