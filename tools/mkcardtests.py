"""mkcardtests: the card's tests, made from the reference build's goldens and the host's start-up.

    python3 -I tools/mkcardtests.py GOLDENS HOSTLOG OUTDIR

GOLDENS is make goldens' folder (levels.sum, title.sum: tools/ref/goldens.sh); HOSTLOG a host run's output, for the
port's own lines, which the reference lacks: its version and build (doom/oobuild.h), and OO_LoadData's. Writes
OUTDIR/title.test, e1m1.test and e2m7.test, oo2-test scripts that wait for COM1's prompt, check the screen's shell is
at GAMES: (the card makes it the current folder, where DOOM.APP is), and type DOOM on the USB keyboard:
- title: DOOM starts, prints the host's version and build line, reads the port PWAD to the host's sum, and draws the
  title page to the reference's frame; then once more from SYSTEM:/, by DOOM.APP's path, so that DOOM finds its
  bundle by its own path (PROC_PATH, #90), not the current folder: the PWAD's sum and the title page again;
- e1m1, e2m7: -warp loads the level to the reference's state (every thing, player and sector), and a tic later
  draws the reference's first frame; E2M7 has the SIDEDEFS over a zone block.
Each ends on the last word of DOOM's stack report. Exit 1 if an input lacks what a test needs."""
import sys

PROMPT = "SYSTEM:/>"  # COM1's terminal's prompt (OODOS 2.13): DOOM is typed on the screen, which COM1 doesn't show
START = "00000000"  # the frame checksum before any frame is drawn: never a page


def main(argv):
    if len(argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    gold, host, out = argv[1:]
    levels = {}
    for l in open(gold + "/levels.sum"):
        name, line = l.rstrip("\n").split(" ", 1)
        levels.setdefault(name, []).append(line)
    pages = [l.rstrip("\n") for l in open(gold + "/title.sum") if l.startswith("page ")]
    data = [l.rstrip("\r\n") for l in open(host, encoding="latin-1") if l.startswith("OO_LoadData: ") and " sum " in l]
    build = [l.rstrip("\r\n") for l in open(host, encoding="latin-1") if l.startswith("One Off Doom ")]
    if (len(build) != 1 or len(data) != 1 or not pages or pages[-1].endswith(START)
            or any(len(levels.get(m, [])) != 2 for m in ("E1M1", "E2M7"))):
        print("mkcardtests: %s or %s lacks the build line, the OO_LoadData line, the title's page, E1M1 or E2M7"
              % (gold, host), file=sys.stderr)
        return 1

    def test(name, args, waits, again=None):
        with open("%s/%s.test" % (out, name), "w") as f:
            f.write("# Made by tools/mkcardtests.py from the goldens and the host's start-up: never edit.\n")
            f.write("fail Error:\nfail stack: overflow\nwait %s\nsleep 1000\nscreen-shows GAMES:/>\nusb DOOM %s\\r\n" % (PROMPT, args))
            # The stack report's last word: a wait stops the run where its text appears, so wait for the line's end
            for w in waits + ["above)"]:
                f.write("wait %s\n" % w)
            if again:
                # Back at the shell, once DOOM has quit: SYSTEM:/ made current, and DOOM started there by its
                # bundle's path. No check for GAMES:/> first: the first start's prompt row is still on the screen,
                # so it would pass at once (#92); SYSTEM:/> after the CD is the check that tells.
                f.write("sleep 2000\nusb CD SYSTEM:/\\r\nsleep 1000\nscreen-shows SYSTEM:/>\n"
                        "usb GAMES:/DOOM.APP %s\\r\n" % args)
                for w in again + ["above)"]:
                    f.write("wait %s\n" % w)

    test("title", "-oosum -ooquit 10 -oodetail 0", [build[0], data[0], pages[-1]], [data[0], pages[-1]])
    test("e1m1", "-warp 1 1 -oosum -oosingle -ooquit 2 -oodetail 0", [data[0]] + levels["E1M1"])
    test("e2m7", "-warp 2 7 -oosum -oosingle -ooquit 2 -oodetail 0", [data[0]] + levels["E2M7"])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
