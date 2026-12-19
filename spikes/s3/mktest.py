"""mktest: writes s3.test, S3's oo2-test script, with what s3test.c should print for this WAD.

    python3 -I spikes/s3/mktest.py WAD OUT

It reads the WAD on the host: the lump count, E1M1's ten lumps' byte total, and the CRC-32 of PLAYPAL, E1M1's
SIDEDEFS and TITLEPIC. OUT carries figures from the WAD, so it goes in build/ and is never committed. A missing or
unreadable WAD is an error, never a skip.
"""
import struct
import sys
import zlib


def main(argv):
    if len(argv) != 3:
        print("usage: mktest.py WAD OUT", file=sys.stderr)
        return 2
    try:
        data = open(argv[1], "rb").read()
    except OSError as e:
        raise SystemExit("mktest: no WAD: %s" % e)
    ident, n, ofs = struct.unpack_from("<4sii", data, 0)
    if ident != b"IWAD":
        raise SystemExit("mktest: %s isn't an IWAD" % argv[1])
    lumps = [struct.unpack_from("<ii8s", data, ofs + 16 * i) for i in range(n)]
    names = [l[2].rstrip(b"\0").decode("latin-1") for l in lumps]

    def crc(i):
        pos, size, _ = lumps[i]
        return "s3: crc %s %d bytes %08X" % (names[i], size, zlib.crc32(data[pos:pos + size]) & 0xFFFFFFFF)

    m = names.index("E1M1")
    total = sum(lumps[m + i][1] for i in range(1, 11))
    expect = ["s3: lumps %d" % n, "s3: E1M1 10 lumps %d bytes" % total,
              crc(names.index("PLAYPAL")), crc(names.index("SIDEDEFS", m)), crc(names.index("TITLEPIC"))]
    out = ["# S3: made by mktest.py from the WAD; never committed.", "fail s3: FAIL", "wait SYSTEM:/> ",
           "usb S3TEST\\r"] + ["wait " + e for e in expect] + ["wait s3: done", "wait SYSTEM:/> "]
    with open(argv[2], "w") as f:
        f.write("\n".join(out) + "\n")
    print("mktest: %d lumps; checks %s" % (n, ", ".join(e.split()[2] if "crc" in e else e.split()[1] for e in expect)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
