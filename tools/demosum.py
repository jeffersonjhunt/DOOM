"""demosum: compares a demo run's per-tic checksums with the goldens, tic for tic.

    python3 -I tools/demosum.py [--logic] [--first N] [--draw W S1,S2,...] GOLDEN RUN

GOLDEN is a goldens file (tools/ref/goldens.sh); RUN is the output of a run with DOOMSUM set: its "tic ..." lines, and
-timedemo's last line, "timed N gametics". Exit 0 if every tic matches, there is at least one, and the run reached
the demo's end (N is the number of tics); otherwise what differs, and exit 1. Zero compared is not a pass, and a run
that stopped early (a crash, an I_Error) fails even if its tics so far match.

--logic compares the game alone, for a run with -nodraw: every field but rnd (M_Random's index, which the screen
wipe draws from, and -nodraw skips the wipe) and fb (the frame). --first N compares the first N tics whole, for a run
stopped after them (-ooquit): it needs at least N, and not the demo's end.

--draw W S1,S2,... is for a run drawn only in windows of W tics from tic lines S1, S2, ... (-oodraw, -oowin: host/
i_video_host.c): every field of every tic but fb, and fb on the lines that show a window's frames, S+1 to S+W. It
needs the demo's end. Each window must have drawn: no frame on S+1 to S+W may be 00000000 (nothing drawn yet), and
they must not all be the frame on line S (the last one drawn before the window). It can't be given with --logic.
"""
import re
import sys


def unwrap(line):
    """A card's line as COM1 shows it, without the ESC _ and ESC \\ that carry it there (src/oo2/oosay.c)."""
    return re.sub("\x1b[_\\\\]", "", line)


def tics(path, logic=False):
    with open(path, errors="replace") as f:
        out = [l.rstrip("\r\n") for l in map(unwrap, f) if l.startswith("tic ")]
    if logic:
        out = [re.sub(r" fb [0-9a-f]+$", "", re.sub(r" rnd -?\d+", "", l)) for l in out]
    return out


def timed(path):
    """-timedemo's count of gametics, from its last line; None if the run never got there."""
    with open(path, errors="replace") as f:
        found = re.findall(r"timed (\d+) gametics", f.read())
    return int(found[-1]) if found else None


def main(argv):
    argv = list(argv)
    logic = "--logic" in argv
    if logic:
        argv.remove("--logic")
    draw = None
    if "--draw" in argv:
        i = argv.index("--draw")
        draw = (int(argv[i + 1]), [int(s) for s in argv[i + 2].split(",")])
        del argv[i:i + 3]
    first = None
    if "--first" in argv:
        i = argv.index("--first")
        first = int(argv[i + 1])
        del argv[i:i + 2]
    if len(argv) != 3 or (first is not None and first < 1) or (logic and draw is not None):
        print("usage: demosum.py [--logic] [--first N] [--draw W S1,S2,...] GOLDEN RUN", file=sys.stderr)
        return 2
    try:
        gold, run = tics(argv[1], logic), tics(argv[2], logic)
    except OSError as e:
        print("demosum: %s" % e, file=sys.stderr)
        return 1
    if not gold or not run:
        print("demosum: no tics in %s" % (argv[1] if not gold else argv[2]), file=sys.stderr)
        return 1
    if first is not None:
        if len(run) < first or len(gold) < first:
            print("demosum: %d tics, fewer than the %d asked for" % (min(len(run), len(gold)), first),
                  file=sys.stderr)
            return 1
        gold, run = gold[:first], run[:first]
    drawn = 0
    if draw is not None:
        w, starts = draw
        shown = set(t for s in starts for t in range(s + 1, s + w + 1))
        drawn = sum(1 for i in range(min(len(gold), len(run))) if i in shown)
        if not drawn:
            print("demosum: no window's frame is in the run", file=sys.stderr)
            return 1
        fb = [re.search(r" fb ([0-9a-f]+)$", l) for l in run]
        for s in starts:
            seen = [fb[t].group(1) for t in range(s + 1, min(s + w + 1, len(run))) if fb[t]]
            before = fb[s].group(1) if s < len(run) and fb[s] else None
            if not seen or "00000000" in seen or all(f == before for f in seen):
                print("demosum: the window from tic %d drew no frame" % s, file=sys.stderr)
                return 1
        for i in range(min(len(gold), len(run))):
            if i not in shown:
                gold[i] = re.sub(r" fb [0-9a-f]+$", "", gold[i])
                run[i] = re.sub(r" fb [0-9a-f]+$", "", run[i])
    for i, (g, r) in enumerate(zip(gold, run)):
        if g != r:
            print("demosum: tic %d differs\n  golden: %s\n  run:    %s" % (i, g, r), file=sys.stderr)
            return 1
    if first is not None:
        print("demosum: the first %d tics match" % first)
        return 0
    if len(gold) != len(run):
        print("demosum: %d tics, against the goldens' %d" % (len(run), len(gold)), file=sys.stderr)
        return 1
    n = timed(argv[2])
    if n != len(run):
        print("demosum: the run didn't reach the demo's end (timed %s gametics, %d tics)" % (n, len(run)),
              file=sys.stderr)
        return 1
    if draw is not None:
        print("demosum: %d tics match, and %d frames in %d windows" % (len(run), drawn, len(draw[1])))
        return 0
    print("demosum: %d tics match" % len(run))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
