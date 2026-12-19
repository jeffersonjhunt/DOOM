"""mkfxtab: FixedMul's quarter-square table, as the OO-2 loads it (spikes/s1/fixed.s).

    python3 -I tools/mkfxtab.py OUT

q(s) = floor(s * s / 4) for s 0-131071: 524,288 bytes, which fill eight 64 KB banks as they are read. The first four
banks are each entry's low 16 bits, little-endian, entry s at 2s; the last four, its high 16 bits, the same way.
"""
import struct
import sys

ENTRIES = 131072


def table():
    q = [s * s // 4 for s in range(ENTRIES)]
    assert q[-1] < 1 << 32
    lo = struct.pack("<%dH" % ENTRIES, *(v & 0xFFFF for v in q))
    hi = struct.pack("<%dH" % ENTRIES, *(v >> 16 for v in q))
    return lo + hi


def main(argv):
    if len(argv) != 2:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    data = table()
    assert len(data) == 8 * 65536
    with open(argv[1], "wb") as f:
        f.write(data)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
