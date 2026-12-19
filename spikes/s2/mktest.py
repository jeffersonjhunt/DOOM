"""mktest: writes s2.test, S2's oo2-test script, with the colours s2test.c's patterns should show.

    python3 -I spikes/s2/mktest.py OUT

Pixel (x, y) of pattern k is palette index ((y & 127) + 3x + k) & 255, and index i is colour 0x0RGB with
R = i >> 4, G = i & 15, B = 5 (s2test.c). The tile layer is 320 x 240 doubled, so it shows at (2x, 2y) to
(2x + 1, 2y + 1) of the 640 x 480 screen; each sample is checked at one corner or the other, in turn.

The samples sit either side of tile boundaries, in every column of tiles, on the texture's wrap (y 127/128), and at
the edges. Every column of tiles is sampled low on the screen too, because a column whose tiles crossed a bank would go
wrong only past the boundary, in its lower rows.
A script whose samples were all one colour would prove nothing, so this refuses one.
"""
import sys

PAT_A, PAT_B = 0, 101
XS = [16 * t + e for t in range(20) for e in (0, 15)]     # both edges of every column of tiles
YS = [0, 1, 15, 16, 127, 128, 129, 143, 144, 223, 224, 238, 239]


def colour(x, y, k):
    i = ((y & 127) + 3 * x + k) & 255
    return "%X%X5" % (i >> 4, i & 15)


def checks(k):
    lines, seen = [], set()
    for n, y in enumerate(YS):
        for m, x in enumerate(XS[n % 2::2]):     # half the columns each row, the other half the next
            c = colour(x, y, k)
            seen.add(c)
            d = (n + m) & 1                       # one corner of the doubled pixel or the other
            lines.append("pixel %d %d %s" % (2 * x + d, 2 * y + d, c))
    if len(seen) < 2:
        raise SystemExit("mktest: every sample is one colour: the test would prove nothing")
    return lines


def main(argv):
    if len(argv) != 2:
        print("usage: mktest.py OUT", file=sys.stderr)
        return 2
    a, b = checks(PAT_A), checks(PAT_B)
    if all(colour(x, y, PAT_A) == colour(x, y, PAT_B) for x in XS for y in YS):
        raise SystemExit("mktest: patterns A and B look the same: the flip would prove nothing")
    out = ["# S2: made by mktest.py; the colours are s2test.c's patterns.", "fail s2: FAIL", "wait SYSTEM:/> ",
           "usb S2TEST\\r", "wait s2: A shown", "sleep 100"] + a + [
           "type x", "wait s2: B shown", "sleep 100"] + b + ["type x", "wait s2: done", "wait SYSTEM:/> "]
    with open(argv[1], "w") as f:
        f.write("\n".join(out) + "\n")
    print("mktest: %d pixel checks, %d colours in A, %d in B" % (len(a) + len(b), len({l.split()[3] for l in a}),
                                                                 len({l.split()[3] for l in b})))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
