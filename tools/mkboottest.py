"""mkboottest: writes the card's boot test from the host build's start-up log.

    python3 -I tools/mkboottest.py HOST.log OUT.test

D2: DOOM starts on the card as far as the status bar (ST_Init), and reads the port's data PWAD to the same values as
the host build: OO_LoadData's checksum line must be the host's, character for character. Any "Error:" fails it.
"""
import sys


def main(argv):
    if len(argv) != 3:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    lines = [l.rstrip("\r\n") for l in open(argv[1], encoding="latin-1")]
    data = [l for l in lines if l.startswith("OO_LoadData: ") and " sum " in l]
    status = [l for l in lines if l.startswith("ST_Init: ")]
    if len(data) != 1 or len(status) != 1:
        print("mkboottest: %s has %d OO_LoadData and %d ST_Init lines, not 1 each" % (argv[1], len(data), len(status)),
              file=sys.stderr)
        return 1
    with open(argv[2], "w") as f:
        f.write("# Made by tools/mkboottest.py from the host build's start-up: never edit.\n")
        f.write("fail Error:\nwait SYSTEM:/> \nusb WAD:/DOOM\\r\n")
        f.write("wait %s\nwait %s\n" % (data[0], status[0]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
