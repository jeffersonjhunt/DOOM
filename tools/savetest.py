"""savetest: a game saved and loaded plays on exactly as it would have (D10, #15), on the host build.

    python3 -I tools/savetest.py OUTDIR WADDIR DEMO.lmp DOOM [DOOM...]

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


def lines(log):
    """-oosum's tic lines, as {tic: the game's fields}"""
    out = {}
    with open(log, errors="replace") as f:
        for l in f:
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


def compare(a, c, start, what):
    la, lc = lines(a), lines(c)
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
        saves = re.findall(r"oosave (\d+) slot (\d+) demo (\d+) size (\d+) specials (\d+) targets (\d+)", f.read())
    if len(saves) != len(saveat):
        raise Fail(f"{demo}: {len(saves)} saves made, not {len(saveat)}")
    for t, slot, d, size, specials, targets in saves:
        if int(specials) == 0 or int(targets) == 0:
            raise Fail(f"{demo}: the save at tic {t} holds {specials} specials and {targets} targets")
    records = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=len(saves)) as pool:
        jobs = [(t, pool.submit(run, doom, outdir, waddir, demo, f"c{slot}.log", "-ooloadat", t, slot, d))
                for t, slot, d, size, specials, targets in saves]
        for (t, job), s in zip(jobs, saves):
            n += compare(a, job.result(), int(t), f"{demo} loaded at tic {t}")
            records.append(f"tic {t}: {int(s[3]):,} bytes, {s[4]} specials, {s[5]} targets")
    return n, records


def main(argv):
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
