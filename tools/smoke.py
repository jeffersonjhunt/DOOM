"""smoke: the windows a demo's smoke test draws (D4): the first, from tic line 0, and K more at random tic lines.

    python3 -I tools/smoke.py SEED GOLDEN [W] [K]

prints S1,S2,...: tic lines, each the start of a window of W tics (35 if not given), K of them after the first
(3 if not given), apart, inside the demo's GOLDEN.sum. The same SEED gives the same windows: a test prints its
seed, so a failure can be run again.
"""
import random
import sys


def main(argv):
    if len(argv) not in (3, 4, 5):
        print(__doc__.strip().split("\n\n")[1], file=sys.stderr)
        return 2
    seed, golden = int(argv[1]), argv[2]
    w = int(argv[3]) if len(argv) > 3 else 35
    k = int(argv[4]) if len(argv) > 4 else 3
    with open(golden) as f:
        n = sum(1 for l in f if l.startswith("tic "))
    if n < (k + 2) * w:
        print("smoke: %s has %d tics, too few for %d windows of %d" % (golden, n, k + 1, w), file=sys.stderr)
        return 1
    rng = random.Random(seed)
    # k windows apart from each other and from the first: sorted starts in [w + 1, n - w - 1), each w + 1 after
    # the last, chosen as k points in the room left over
    room = n - w - 1 - (w + 1) - k * (w + 1)
    gaps = sorted(rng.randint(0, room) for _ in range(k))
    starts = [0] + [w + 1 + g + i * (w + 1) for i, g in enumerate(gaps)]
    print(",".join(str(s) for s in starts))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
