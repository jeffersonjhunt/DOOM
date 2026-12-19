"""demosum: compares a demo run's per-tic checksums with the goldens, tic for tic.

    python3 -I tools/demosum.py GOLDEN RUN

GOLDEN is a goldens file (tools/ref/goldens.sh); RUN is the output of a run with DOOMSUM set, of which only the
"tic ..." lines count. Exit 0 if every tic matches and there is at least one; otherwise the first difference and
exit 1. A run that printed no tics fails: zero compared is not a pass.
"""
import sys


def tics(path):
    with open(path, errors="replace") as f:
        return [l.rstrip("\n") for l in f if l.startswith("tic ")]


def main(argv):
    if len(argv) != 3:
        print("usage: demosum.py GOLDEN RUN", file=sys.stderr)
        return 2
    try:
        gold, run = tics(argv[1]), tics(argv[2])
    except OSError as e:
        print("demosum: %s" % e, file=sys.stderr)
        return 1
    if not gold or not run:
        print("demosum: no tics in %s" % (argv[1] if not gold else argv[2]), file=sys.stderr)
        return 1
    for i, (g, r) in enumerate(zip(gold, run)):
        if g != r:
            print("demosum: tic %d differs\n  golden: %s\n  run:    %s" % (i, g, r), file=sys.stderr)
            return 1
    if len(gold) != len(run):
        print("demosum: %d tics, against the goldens' %d" % (len(run), len(gold)), file=sys.stderr)
        return 1
    print("demosum: %d tics match" % len(run))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
