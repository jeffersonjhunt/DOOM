"""savetest: a game saved and loaded plays on exactly as it would have (D10, #15), on the host build.

    python3 -I tools/savetest.py OUTDIR WADDIR DEMO.lmp DOOM [DOOM...]
    python3 -I tools/savetest.py --card HOST.log CARD.log
    python3 -I tools/savetest.py --settings CARD.log

--card checks the card's run (make cardsavetest, the Done line): CARD.log holds two runs of the E1M2 demo, the first
saving at one tic line and the second loading that save (from its "ooload" line on). The first's lines must equal
HOST.log's, the host build saving at the same tic, and the second's, from the save's tic, too, to the demo's end; the
save must hold a special and a thing with a target, and the demo's place must be the host's.

--settings checks test/settings.test's run (make settingstest): two "oosettings" lines, the second's screen size and
music volume each one below the first's, and its first save named OOTEST; the first's must be a fresh card's, id's
defaults (screen 9, music 8) and an empty slot.

WADDIR holds doom.wad and oodoom.wad; DEMO.lmp is tools/mkdemo.py's E1M2 run. For each DOOM (the host build, and the
same built with a 1 KB save buffer, so a save is written out and read back in many pieces):
  - E1M2: the demo played straight through (A); played again saving at six tic lines (B: -oosaveat), whose lines
    must equal A's; and six runs each loading one save and playing on (C: -ooloadat), whose lines from that tic on
    must equal A's, to the demo's end;
  - DEMO1-3 (the WAD's): the same with one save, at the middle.
Each save must hold at least one special and one thing with a target: a save of an empty moment tests little.
The lines compared are -oosum's game fields: not gt (gametic, which a loaded run counts from its load), rnd
(M_Random's, which the screen wipe of a load draws from) or fb (the frame). Zero lines compared is a failure, and a
run that stops before the demo's end fails too. The saves' sizes are printed, a record, not a check.
"""
import concurrent.futures
import os
import re
import shutil
import subprocess
import sys

SAVEAT = (100, 250, 400, 550, 700, 850)


def lines(log, text=None):
    """-oosum's tic lines, as {tic: the game's fields}: from the file, or from TEXT (a card's, COM1's ESC _ and ESC \\
    taken out)"""
    out = {}
    if text is None:
        with open(log, errors="replace") as f:
            text = f.read()
    for l in re.sub("\x1b[_\\\\]", "", text).replace("\r", "").splitlines():
        m = re.match(r"tic (\d+) gt -?\d+ rnd -?\d+ (prnd .*) fb [0-9a-f]+$", l.rstrip())
        if m:
            out[int(m.group(1))] = m.group(2)
    return out


def timed(log):
    with open(log, errors="replace") as f:
        return re.search(r"timed (\d+) gametics", f.read()) is not None


class Fail(Exception):
    pass


def run(doom, outdir, waddir, demo, log, *args):
    env = dict(os.environ, HOME=outdir, DOOMWADDIR=waddir)
    with open(os.path.join(outdir, log), "w") as f:
        subprocess.run([doom, "-timedemo", demo, "-oosum", *args], cwd=outdir, env=env, stdout=f,
                       stderr=subprocess.STDOUT, timeout=600)
    path = os.path.join(outdir, log)
    if not timed(path):
        raise Fail(f"{log}: the run stopped before the demo's end")
    return path


def compare(a, c, start, what, la=None, lc=None):
    la, lc = la or lines(a), lc or lines(c)
    want = {t: v for t, v in la.items() if t >= start}
    if not want or not lc:
        raise Fail(f"{what}: no tic lines to compare")
    for t in sorted(want):
        if lc.get(t) != want[t]:
            raise Fail(f"{what}: tic {t} differs:\n  straight: {want[t]}\n  this run: {lc.get(t)}")
    extra = sorted(set(lc) - set(want))
    if extra:
        raise Fail(f"{what}: tic lines the straight run hasn't, from {extra[0]}")
    return len(want)


def one(doom, outdir, waddir, demo, saveat):
    """A demo straight, with saves, and loaded at each: (lines compared, the saves' records)"""
    os.makedirs(outdir, exist_ok=True)
    a = run(doom, outdir, waddir, demo, "a.log")
    if saveat is None:
        saveat = (max(lines(a)) // 2,)
    b = run(doom, outdir, waddir, demo, "b.log", "-oosaveat", *map(str, saveat))
    n = compare(a, b, 0, f"{demo} saving")
    with open(b, errors="replace") as f:
        saves = re.findall(SAVE, f.read())
    for s in saves:
        if s[7] != "ok":
            raise Fail(f"{demo}: the save at tic {s[0]} wasn't made")
    if len(saves) != len(saveat):
        raise Fail(f"{demo}: {len(saves)} saves made, not {len(saveat)}")
    for t, slot, d, size, specials, targets, ms, ok in saves:
        if int(specials) == 0 or int(targets) == 0:
            raise Fail(f"{demo}: the save at tic {t} holds {specials} specials and {targets} targets")
    records = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=len(saves)) as pool:
        jobs = [(t, pool.submit(run, doom, outdir, waddir, demo, f"c{slot}.log", "-ooloadat", t, slot, d))
                for t, slot, d, size, specials, targets, ms, ok in saves]
        for (t, job), s in zip(jobs, saves):
            n += compare(a, job.result(), int(t), f"{demo} loaded at tic {t}")
            records.append(f"tic {t}: {int(s[3]):,} bytes, {s[4]} specials, {s[5]} targets, {s[6]} ms")
    return n, records


SAVE = r"oosave (\d+) slot (\d+) demo (\d+) size (\d+) specials (\d+) targets (\d+) ms (\d+) (ok|fail)"


def card(hostlog, cardlog):
    with open(hostlog, errors="replace") as f:
        host = f.read()
    with open(cardlog, errors="replace") as f:
        text = re.sub("\x1b[_\\\\]", "", f.read()).replace("\r", "")
    try:
        hs, cs = re.search(SAVE, host), re.search(SAVE, text)
        if not hs or not cs:
            raise Fail("no save made, on the host or the card")
        t, slot, d, size, specials, targets, ms, ok = cs.groups()
        if ok != "ok":
            raise Fail(f"the card's save at tic {t} wasn't made")
        if (t, d) != (hs.group(1), hs.group(3)):
            raise Fail(f"the card saved at tic {t}, demo byte {d}; the host at {hs.group(1)}, {hs.group(3)}")
        if int(specials) == 0 or int(targets) == 0:
            raise Fail(f"the card's save holds {specials} specials and {targets} targets")
        load = re.search(r"(?m)^ooload \d+ slot", text)
        cut = load.start() if load else -1
        if cut < 0:
            raise Fail("the card never loaded its save")
        first, second = text[:cut], text[cut:]
        if len(re.findall(r"timed \d+ gametics", first)) != 1 or len(re.findall(r"timed \d+ gametics", second)) != 1:
            raise Fail("a run on the card stopped before the demo's end")
        n = compare(None, None, 0, "the card saving", lines(hostlog), lines(None, first))
        n += compare(None, None, int(t), f"the card loaded at tic {t}", lines(hostlog), lines(None, second))
    except Fail as e:
        print(f"savetest: FAIL: {e}")
        return 1
    print(f"savetest: PASS: the card's {n} tic lines match the host's; its save at tic {t}: {int(size):,} bytes, "
          f"{specials} specials, {targets} targets, {ms} ms")
    return 0


def settings(cardlog):
    with open(cardlog, errors="replace") as f:
        text = re.sub("\x1b[_\\\\]", "", f.read()).replace("\r", "")
    got = re.findall(r"oosettings screen (\d+) music (\d+) save0 ([^\n]*)", text)
    if len(got) != 2:
        print(f"savetest: FAIL: {len(got)} oosettings lines, not 2")
        return 1
    (s1, m1, n1), (s2, m2, n2) = got
    if (int(s1), int(m1), n1.strip()) != (9, 8, "empty slot"):
        print(f"savetest: FAIL: not a fresh card: the first run had screen {s1} music {m1} save0 {n1!r}, not id's "
              f"defaults (9, 8) and an empty slot")
        return 1
    if int(s2) != int(s1) - 1 or int(m2) != int(m1) - 1 or n2.strip() != "OOTEST" or n1.strip() == "OOTEST":
        print(f"savetest: FAIL: the settings went from screen {s1} music {m1} save0 {n1!r} to screen {s2} "
              f"music {m2} save0 {n2!r}")
        return 1
    print(f"savetest: PASS: the settings came back from DOOM.CFG (screen {s1} to {s2}, music {m1} to {m2}), and "
          f"the Load menu lists the save {n2.strip()!r}")
    return 0


def main(argv):
    if len(argv) == 3 and argv[1] == "--settings":
        return settings(argv[2])
    if len(argv) == 4 and argv[1] == "--card":
        return card(argv[2], argv[3])
    if len(argv) < 5:
        sys.exit(__doc__)
    outdir, waddir, lmp, dooms = argv[1], os.path.abspath(argv[2]), argv[3], argv[4:]
    total = 0
    try:
        for doom in dooms:
            doom = os.path.abspath(doom)
            name = os.path.basename(doom)
            for demo, saveat in (("ooe1m2", SAVEAT), ("demo1", None), ("demo2", None), ("demo3", None)):
                d = os.path.join(outdir, name, demo)
                shutil.rmtree(d, ignore_errors=True)
                os.makedirs(d)
                if demo == "ooe1m2":
                    shutil.copy(lmp, os.path.join(d, "ooe1m2.lmp"))
                n, records = one(doom, d, waddir, demo, saveat)
                total += n
                print(f"savetest: {name} {demo}: {n} tic lines match; saves at " + "; ".join(records))
    except Fail as e:
        print(f"savetest: FAIL: {e}")
        return 1
    print(f"savetest: PASS: {total} tic lines compared")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
