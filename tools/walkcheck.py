"""walkcheck: checks make walktest's run (test/walk.test) from the positions DOOM printed (-oopos).

    python3 -I tools/walkcheck.py LOG

Each line is "oopos tic T x X y Y angle A" (src/oo2/i_input.c). The run passes if the player started at E1M1's
start, turned to face east (the mouse's quarter turn), stood at the first door, and ended past it."""
import re
import sys

START = (1056, -3616)
DOOR_NEAR = 1536    # the door's line on the corridor's side (line 151)
DOOR_FAR = 1552     # and on the far side (line 152)


def main():
    text = open(sys.argv[1], encoding="latin-1").read().replace("\r", "")
    text = re.sub("\033[_\\\\]", "", text)
    pos = [tuple(int(v) for v in m) for m in
           re.findall(r"^oopos tic (\d+) x (-?\d+) y (-?\d+) angle (\d+)$", text, re.M)]
    if not pos:
        sys.exit("walkcheck: no positions printed")
    fails = []
    if (pos[0][1], pos[0][2]) != START:
        fails.append("the first position %s isn't E1M1's start %s" % (pos[0][1:3], START))
    if not any(p[3] == 0 for p in pos):
        fails.append("the player never faced east (the mouse's turn)")
    if not any(DOOR_NEAR - 32 <= p[1] < DOOR_NEAR and p[3] == 0 for p in pos):
        fails.append("the player never stood at the door facing it")
    last = pos[-1]
    if last[1] <= DOOR_FAR:
        fails.append("the player ended at x %d, not past the door (x > %d)" % (last[1], DOOR_FAR))
    print("walkcheck: %d positions; the last at tic %d: x %d y %d angle %d" % (len(pos), *last))
    if fails:
        for f in fails:
            print("walkcheck: FAIL: " + f)
        sys.exit(1)
    print("walkcheck: PASS: through E1M1's first door")


main()
