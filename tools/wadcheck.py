"""wadcheck: refuses any file but the registered DOOM v1.9 IWAD the port is built and tested against.

    python3 -I tools/wadcheck.py FILE

Exit 0 if FILE has the WAD's size and MD5 (docs/BUILD.md); otherwise a message and exit 1.
"""
import hashlib
import sys

SIZE = 11159840
MD5 = "1cd63c5ddff1bf8ce844237f580e9cf3"


def main(argv):
    if len(argv) != 2:
        print("usage: wadcheck.py FILE", file=sys.stderr)
        return 2
    try:
        with open(argv[1], "rb") as f:
            data = f.read()
    except OSError as e:
        print("wadcheck: no WAD: %s" % e, file=sys.stderr)
        return 1
    md5 = hashlib.md5(data).hexdigest()
    if len(data) != SIZE or md5 != MD5:
        print("wadcheck: %s is not the DOOM v1.9 IWAD: %d bytes, MD5 %s (want %d, %s)"
              % (argv[1], len(data), md5, SIZE, MD5), file=sys.stderr)
        return 1
    print("wadcheck: %s is the DOOM v1.9 IWAD" % argv[1])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
