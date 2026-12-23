"""sfxsum: a demo's sound effects on the card against the host build's (D8, #13).

    python3 -I tools/sfxsum.py HOSTLOG CARDLOG

Each log is a -timedemo run with -oosfxsum, which prints at the demo's end (doom/s_sound.c):
    oosfx starts N sum X        each effect's starts, counted before a channel is found: the game's alone
    oosfxrec nochannel M        starts that found no channel: a record
    oosfxcard on played P refused R finished F stolen S     the card's own (src/oo2/i_sound.c): a record
The oosfx lines must be the same, the card's sound must have been on, and it must have played at least one effect
and refused none. Its voices must have told DOOM they were done: finished and stolen together more than none, and
no fewer than played less 16, the most that may still be playing at the demo's end (D8's review, D8-2). The records are printed, not checked: the card plays its sounds out, and the host's are over at
once, so which starts find a channel differs by design (the owner, 2026-12-22, #13).
"""
import re
import sys


def lines(path, key):
    out = []
    for line in open(path, encoding="latin-1"):
        line = re.sub("\x1b[_\\\\]", "", line).strip()     # a card's line as COM1 carries it (src/oo2/oosay.c)
        if line.startswith(key + " "):
            out.append(line)
    return out


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)
    host, card = argv[1:]
    h, c = lines(host, "oosfx"), lines(card, "oosfx")
    if len(h) != 1 or len(c) != 1:
        sys.exit(f"sfxsum: want one oosfx line in each log; the host has {len(h)}, the card {len(c)}")
    if h[0] != c[0]:
        sys.exit(f"sfxsum: the card's effects differ from the host's:\n  host: {h[0]}\n  card: {c[0]}")
    if h[0].startswith("oosfx starts 0 "):
        sys.exit("sfxsum: no effect started: nothing was compared")
    k = lines(card, "oosfxcard")
    m = re.fullmatch(r"oosfxcard (on|off) played (\d+) refused (\d+) finished (\d+) stolen (\d+)", k[0]) \
        if len(k) == 1 else None
    if not m:
        sys.exit(f"sfxsum: want one oosfxcard line in the card's log, it has {k}")
    if m.group(1) != "on" or int(m.group(2)) == 0 or int(m.group(3)) != 0:
        sys.exit(f"sfxsum: the card's sound didn't play: {k[0]}")
    played, ended = int(m.group(2)), int(m.group(4)) + int(m.group(5))
    if ended == 0 or ended < played - 16:
        sys.exit(f"sfxsum: the card's voices didn't tell DOOM they were done: {k[0]}")
    print(f"sfxsum: {c[0]}, as the host's")
    for rec in lines(host, "oosfxrec"):
        print(f"sfxsum: the host's record: {rec}")
    for rec in lines(card, "oosfxrec") + k:
        print(f"sfxsum: the card's record: {rec}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
