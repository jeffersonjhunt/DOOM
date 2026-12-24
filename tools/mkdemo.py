"""mkdemo: a scripted run of E1M2 as a DOOM 1.9 demo, for the save test (D10, #15); and the profile's E3 scene (P1).

    python3 -I tools/mkdemo.py OUT.lmp [TICS]
    python3 -I tools/mkdemo.py --e3 OUT.lmp

The WAD has no demo of E1M2, so this writes one: TICS (default 1,000) of the player running, turning, strafing,
pressing use and firing, chosen by a fixed seed, so the file is the same each time. It is the port's own data, made by
code, not from the WAD. It is played like id's demos (-timedemo NAME, with NAME.lmp in the current folder), and only
has to be the same run each time, on the host and the card: what it bumps into on the way is its test.

With --e3 it writes the profile's busy E3 room (P1, #17, docs/profile.md): E3M6, Mount Erebus, on ultra-violence,
from its start, where the view takes in more monsters and sprites than any other E3 map's start: the player turns a
little to the right (11 tics), fires the pistol twice, which wakes the monsters, and stands while they come on. The
scene saves at tic line E3SAVE and draws the E3FRAMES tics after it, and the demo ends there.

The format is id's (g_game.c, G_DoPlayDemo and G_ReadDemoTiccmd): 13 bytes of header (version 109, skill, episode,
map, deathmatch, respawn, fast, nomonsters, the console player, four players in game), then 4 bytes a tic (forward,
side, the turn's high byte, buttons), then 0x80.
"""
import sys

SKILL = 3                   # ultra-violence: the most monsters, for targets to chase
BT_ATTACK, BT_USE = 1, 2
E3SAVE, E3FRAMES = 150, 35  # the profile's E3 scene (P1): the Makefile's E3SAVE is this


def e3scene():
    out = []
    for t in range(E3SAVE + E3FRAMES):
        turn = -2 & 0xFF if t < 11 else 0                       # about 31 degrees right: the most monsters in view
        buttons = BT_ATTACK if 11 <= t < 19 and t % 4 < 2 else 0  # two shots
        out.append(bytes((0, 0, turn, buttons)))
    return b"".join(out)


def ticcmds(tics):
    seed = 0x1d10
    out = []

    def rnd(n):
        nonlocal seed
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        return (seed >> 16) % n

    while len(out) < tics:
        length = 10 + rnd(40)
        kind = rnd(10)
        forward = 50 if kind < 7 else (-25 if kind == 7 else 0)   # run, mostly; now and then back off or stand
        side = (rnd(3) - 1) * 40 if kind >= 8 else 0
        turn = (rnd(9) - 4) & 0xFF                                # -4 to 4: up to about 6 degrees a tic
        fire = rnd(3) == 0
        for t in range(length):
            buttons = (BT_USE if t % 15 == 7 else 0) | (BT_ATTACK if fire and t % 4 < 2 else 0)
            out.append(bytes((forward & 0xFF, side & 0xFF, turn, buttons)))
    return b"".join(out[:tics])


def main(argv):
    if len(argv) == 3 and argv[1] == "--e3":
        with open(argv[2], "wb") as f:
            f.write(bytes((109, SKILL, 3, 6, 0, 0, 0, 0, 0, 1, 0, 0, 0)) + e3scene() + b"\x80")
        return 0
    if len(argv) not in (2, 3) or argv[1].startswith("-"):
        sys.exit(__doc__)
    tics = int(argv[2]) if len(argv) == 3 else 1000
    head = bytes((109, SKILL, 1, 2, 0, 0, 0, 0, 0, 1, 0, 0, 0))
    with open(argv[1], "wb") as f:
        f.write(head + ticcmds(tics) + b"\x80")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
