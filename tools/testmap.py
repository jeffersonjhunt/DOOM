"""testmap: the tests by category, chosen from the branch's diff (#45).

    python3 -I tools/testmap.py --self-test          every tracked file is placed, every category's target exists, and
                                                     each file of the Makefile's PORTSRC selects static (#68)
    python3 -I tools/testmap.py --show [BASE]        what the diff from BASE (origin/main's merge base) selects; its
                                                     last line, `names: ...`, is that as names for --gate
    python3 -I tools/testmap.py --check MAKE [BASE]  the self-test, then the selected categories, each timed
    python3 -I tools/testmap.py --gate MAKE          make clean, then every category but slow, each timed
    python3 -I tools/testmap.py --gate MAKE NAME...  make clean, then the named categories, each timed

--gate is the gate's command, at a desk (make gate, make gate CATS="NAME...") and in a job on the fleet's Actions
runner (.gitea/workflows/gate.yaml), where whoever starts the run names what it tests: the names follow the command
(forge.py gate start ... --args "static unit cards"). A name is a category (static unit input cards screen host
logic), all (those seven, as no name), slow (make demotest-full, the three demos drawn, side by side; a run of its
own, so it is named alone), or none (the self-tests only). A name that is none of these is an error, exit 2, before
anything runs. A job's clone is one commit with no history, so what the branch changed is not worked out there: with
names the run says `NOT run:` for it, and --show at a desk, where the history is, prints the names.

Each path maps to the categories that test it (PATHS, first match). A file placed in no category says so with an
empty set: docs, the spikes, the profiler. The Makefile is mapped by statement: a changed line in a rule selects the
rule's categories (RULES, by its target); in a variable's assignment, the categories of every rule using it; a comment
or a blank line, nothing; anything this can't place, every category. A path no entry matches selects every category
too, and fails the self-test, so the map is kept up to date.

--check and --gate run the categories fastest first and stop at the first failure. Both take a lock (DOOM_GATE_LOCK,
by default oodoom-gate.lock in the repo's shared git folder, seen by every worktree) and wait on it, so two never run at
once: the emulator runs flat out, and two at once slow each other into timeouts. The lock file names its holder. It is
an flock, so it holds across containers only where their shared mount supports flock. Running a test target directly
(make videotest) takes no lock. The figures printed are records.

The slow category (make demotest-full) is never chosen by a diff: it runs before D11 and X7 are accepted (the owner,
2026-12-20), by its name.
"""
import fcntl
import fnmatch
import os
import re
import subprocess
import sys
import time

# The categories, fastest first, and their make targets (the owner, 2026-12-21, #45)
CATEGORIES = [
    ("static", ["gatetest", "oocheck", "proftest"]),
    ("unit", ["unittest"]),
    ("input", ["walktest"]),
    ("cards", ["cardtest", "settingstest"]),
    ("screen", ["videotest", "pagetest"]),
    ("host", ["hosttest", "savetest"]),
    ("logic", ["demotest", "cardsavetest"]),
]
ALL = frozenset(c for c, _ in CATEGORIES)
# slow: never chosen by a diff, and never run with another category. The card and the goldens are built first, then
# the three demos run side by side, an emulator each (73 minutes at D11; about 3 hours one after another)
SLOW = ("slow", ["demotest-full"])
SLOWFIRST = ["build/doom.img", "build/goldens/demo1.sum"]
NONE = frozenset()


def cats(*names):
    for n in names:
        if n not in ALL:
            raise SystemExit(f"testmap: no category {n}")
    return frozenset(names)


# id's game code (doom/*.c but i_*.c): every file is checked by oocheck, runs in the host build, and is
# linked into DOOM.816, so the cards' tests start it (a size change moves the others in the banks). The demos run all
# of it but the menus, the automap, the intermission and the finale.
NOLOGIC = {"m_menu", "am_map", "wi_stuff", "f_finale"}
SCREEN = {"v_video", "f_wipe", "st_lib", "st_stuff", "hu_lib", "hu_stuff", "m_menu", "d_main", "w_wad"}
INPUT = {"g_game", "d_main", "d_net", "p_user", "m_menu", "m_misc", "m_cheat"}  # m_misc: the keys; m_cheat: every key
UNIT = {"m_fixed", "p_sight"}


def gamefile(path):
    base = os.path.basename(path)[:-2]
    c = {"static", "host", "cards"}
    if base not in NOLOGIC:
        c.add("logic")
    if base in SCREEN or base.startswith("r_"):
        c.add("screen")
    if base in INPUT:
        c.add("input")
    if base in UNIT:
        c.add("unit")
    return frozenset(c)


# Each path's categories: the first pattern that matches (fnmatch: * crosses /). A function takes the path.
PATHS = [
    # nothing to test: words, the plan, the spikes (built by hand), records
    # the runner's gate (#86): its test reads the workflow, the builder Dockerfile and the runbook; and a change to
    # the image, or to what its build reads, can reach every test
    (".gitea/workflows/*", cats("static")), ("test/test_gate.py", cats("static")),
    ("tools/builder/README.md", cats("static")), ("tools/builder/*", ALL),
    ("docs/*", NONE), ("reference/*", NONE), ("spikes/*", NONE), (".gitea/*", NONE), (".sdlc/*", NONE),
    ("*.md", NONE), ("LICENSE", NONE), (".gitignore", NONE), (".gitattributes", NONE),
    ("tools/ooprof.py", NONE), ("tools/bspdepth.py", NONE),
    ("tools/testmap.py", NONE),  # its self-test runs on every check
    ("Makefile", "makefile"),
    # the port's version and build (D11): d_main.c alone includes it, so it reaches what d_main.c does
    ("doom/oobuild.h", lambda p: gamefile("doom/d_main.c")),
    # shared by everything on the card, or by every test: every category
    ("doom/*.h", ALL), ("src/port/*", ALL), ("src/compat/*", ALL), ("src/oo2/*.h", ALL), ("host/*", ALL),
    ("doom/i_main.c", ALL), ("src/oo2/i_system.c", ALL), ("src/oo2/oosay.c", ALL),
    ("src/oo2/i_net.c", ALL), ("tools/oo2link.py", ALL), ("tools/wadcheck.py", ALL), ("tools/mkoowad.c", ALL),
    ("tools/ref/*", ALL),  # the goldens, which the card's tests compare with
    # id's platform files: the host build's (i_system, i_net), which makes the expected results for cards, screen and
    # logic, or nobody's (i_video, i_sound: X11 and OSS)
    ("doom/i_system.c", cats("host", "cards", "screen", "logic")), ("doom/i_net.c", cats("host", "cards", "screen", "logic")),
    ("doom/i_video.c", NONE), ("doom/i_sound.c", NONE),
    ("doom/*.c", gamefile),
    ("doom/*", NONE),  # id's notes and Makefile, kept as id left them (THIRD-PARTY.md)
    # the port's assembly and its references (DOOMTEST), and what uses them
    ("src/oo2/fixed.s", cats("unit", "cards", "logic")), ("src/oo2/sight.s", cats("unit", "cards", "logic")),
    ("src/oo2/draw.s", cats("unit", "screen", "cards", "logic")),  # every frame drawn: videotest and the demos' windows
    # the logic's assembly (P3b): it runs in every level, so every test that plays one
    ("src/oo2/think.s", cats("input", "cards", "screen", "logic")),
    ("src/oo2/point.s", cats("input", "cards", "screen", "logic")),  # and the renderer's R_PointOnSide
    ("src/oo2/blocks.s", cats("input", "cards", "screen", "logic")),
    # the port's own C in DOOM.816 is checked by oocheck too (#68), so each file of it selects static: those above
    # select every category, and these four add it
    ("src/oo2/fxtab.c", cats("static", "unit", "cards", "logic")), ("tools/mkfxtab.py", cats("unit", "cards", "logic")),
    ("src/test/*", cats("unit")), ("test/doomtest.test", cats("unit")),
    ("src/oo2/i_input.c", cats("static", "unit", "input", "cards", "logic")),  # every start and every tic
    ("src/oo2/i_video.c", cats("static", "screen", "cards", "logic")),  # the wipe and the flip demotest compares
    # the sound effects (D8): loaded at every start on the card, and compared in demotest
    ("src/oo2/i_sound.c", cats("static", "input", "cards", "screen", "logic")),
    ("tools/mksfx.py", cats("input", "cards", "screen", "logic")),
    # the music (D9): the songs' MP3s on every card, a song started at every level on the card, compared in demotest
    ("tools/mkmusic.py", cats("input", "cards", "screen", "logic")),
    ("tools/mkmusic/*", cats("input", "cards", "screen", "logic")),
    # the tests' own files
    ("test/walk.test", cats("input")), ("tools/walkcheck.py", cats("input")),
    ("test/pages.test", cats("screen")), ("tools/mkpixels.py", cats("screen")),
    ("tools/mkpages.py", cats("screen", "cards")),
    ("tools/mkcardtests.py", cats("cards")), ("test/sight.test", cats("cards")),
    ("tools/smoke.py", cats("logic")), ("tools/sfxsum.py", cats("logic")), ("tools/demosum.py", cats("logic", "host")),
    ("tools/animcount.py", cats("host")),
    ("tools/oocheck.py", cats("static")), ("tools/oocheck/*", cats("static")),
    # the profile (P1): its tool's self-test and fixture, and the profile build's link, in proftest
    ("tools/frameprof.py", cats("static")), ("test/frameprof.log", cats("static")),
    # saves (D10): the host's save test, and the scripted E1M2 run it and the card's save test play
    ("tools/savetest.py", cats("host", "logic", "cards")), ("test/settings.test", cats("cards")), ("tools/mkdemo.py", cats("host", "logic")),
]

# The Makefile's rules by target (a regular expression on the text before the rule's colon), first match
RULES = [
    (r"oocheck|PROBESRC", cats("static")),
    (r"gatetest", cats("static")),
    (r"proftest|PROFASM|\$\(P\)/oo2/%\.s|\$\(P\)/\$\(NAME\)\.816", cats("static")),  # the profile build (P1)
    (r"unittest|\$\(B\)/DOOMTEST\.816", cats("unit")),
    (r"cardtest|\$\(GENTESTS\)", cats("cards")),
    (r"walktest", cats("input")),
    (r"videotest|\$\(B\)/video/.*", cats("screen")),
    (r"pagetest", cats("screen")),
    (r"\$\(B\)/pages/made", cats("screen", "cards")),
    (r"test-cards", cats("unit", "cards")),  # before #45: DOOMTEST and the cards' tests, in one rule
    (r"demotest", cats("logic")),
    (r"hosttest", cats("host")),
    (r"settingstest", cats("cards")),
    (r"cardsavetest|SAVEAT|\$\(B\)/host/savecard\.log", cats("logic")),
    (r"savetest|\$\(B\)/host/doom-buf1k", cats("host")),
    (r"\$\(B\)/OOE1M2\.lmp", cats("host", "logic")),
    (r"\$\(B\)/FXTAB\.BIN", cats("unit", "cards", "logic")),
    (r"\$\(B\)/SFX\.BNK", cats("input", "cards", "screen", "logic")),
    (r"\$\(B\)/host/mkmusic|\$\(B\)/music/made|MKMUSICSRC", cats("input", "cards", "screen", "logic")),
    (r"\$\(B\)/host/title\.log", cats("cards", "screen", "host", "logic")),
    # run by the gate itself, or by hand: no test of theirs to choose; the profile build and its scenes (P1)
    (r"demotest-full|demotest-full-%|comparetest|COMPARE|profile|profile-e3|profile-draw|BLOCKS|run|wad|clean|check|gate|test|\.PHONY", NONE),
    (r"scene-.*|\$\(P\)/.*", NONE),
    # what every test builds on
    (r"all|card|host|goldens|\$\(WAD\)|\$\(B\)(/.*)?|\$\(OOWAD\)|\$\(GEN\)/actions\.h|\.DELETE_ON_ERROR", ALL),
]


def git(*args):
    p = subprocess.run(["git", *args], capture_output=True, text=True)
    if p.returncode:
        raise SystemExit(f"testmap: git {' '.join(args)} failed: {p.stderr.strip()}")
    return p.stdout


def pathcats(path):
    """A path's categories, or None if no entry places it"""
    for pattern, c in PATHS:
        if fnmatch.fnmatchcase(path, pattern):
            return c(path) if callable(c) else c
    return None


# The Makefile's statements: a rule (its header, continuation lines and recipe) or a variable's assignment
ASSIGN = re.compile(r"^([A-Za-z0-9_]+)\s*(:=|\?=|\+=|=)")
RULEHEAD = re.compile(r"^([^\s#=][^:=]*?)\s*::?(?!=)")


def statements(lines):
    """Each line's statement index (None for comments, blanks and lines outside any), and the statements:
    (kind, name or target, first line, last line)"""
    owner = [None] * len(lines)
    stmts = []
    cont = False
    for i, line in enumerate(lines):
        bare = line.strip()
        if cont or (line.startswith("\t") and stmts):
            if not bare.startswith("#") and bare:
                owner[i] = len(stmts) - 1
                stmts[-1][3] = i
            cont = line.rstrip().endswith("\\")
            continue
        if not bare or bare.startswith("#"):
            cont = False
            continue
        m = ASSIGN.match(line)
        if line.startswith("vpath "):
            stmts.append(["directive", "vpath", i, i])
        elif m:
            stmts.append(["var", m.group(1), i, i])
        else:
            m = RULEHEAD.match(line)
            stmts.append(["rule", m.group(1).strip(), i, i] if m else ["other", bare, i, i])
        owner[i] = len(stmts) - 1
        cont = line.rstrip().endswith("\\")
    return owner, stmts


def rulecats(target):
    for pattern, c in RULES:
        if re.fullmatch(pattern, target):
            return c
    return None


def makefile_cats(lines):
    """Each statement's categories, for one version of the Makefile"""
    owner, stmts = statements(lines)
    text = ["\n".join(lines[s[2]:s[3] + 1]) for s in stmts]
    out = {}
    for k, s in enumerate(stmts):
        if s[0] == "rule":
            c = rulecats(s[1])
            out[k] = ALL if c is None else c
        elif s[0] in ("other", "directive"):
            out[k] = ALL
    # a variable: the union of what uses it, through other variables; used by nothing, or in a loop, every category
    def var(k, seen):
        name = stmts[k][1]
        if k in out:
            return out[k]
        if k in seen:
            return ALL
        use = re.compile(r"\$[({]" + re.escape(name) + r"[:)}]")
        prefixes = re.compile(r"\$[({]([A-Za-z0-9_]*)\$")
        c, used = set(), False
        for j, t in enumerate(text):
            if j == k:
                continue
            hit = use.search(t) or any(name.startswith(p) for p in prefixes.findall(t) if p)
            if hit:
                used = True
                c |= var(j, seen | {k}) if stmts[j][0] == "var" else out[j]
        out[k] = frozenset(c) if used else ALL
        return out[k]
    for k, s in enumerate(stmts):
        if s[0] == "var":
            var(k, frozenset())
    return owner, stmts, out


def makefile_diff(base):
    """The categories the Makefile's changed lines select, and why"""
    old = git("show", f"{base}:Makefile").split("\n") if base else []
    new = open("Makefile").read().split("\n")
    oldmap, newmap = makefile_cats(old), makefile_cats(new)
    sel, why = set(), []
    hunks = list(re.finditer(r"^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@",
                             git("diff", "--no-color", "--no-ext-diff", "--no-renames", "-U0", base, "--", "Makefile"),
                             re.M))
    if not hunks:  # changed, but no hunk read: a git setting this didn't expect, so everything
        return ALL, ["Makefile: changed, but no hunk could be read: every category"]
    for h in hunks:
        for start, count, (owner, stmts, out) in ((h.group(1), h.group(2), oldmap), (h.group(3), h.group(4), newmap)):
            start, count = int(start), int(count if count is not None else 1)
            for i in range(start - 1, start - 1 + count):
                k = owner[i] if i < len(owner) else None
                if k is None:
                    continue
                c = out[k]
                sel |= c
                why.append((i + 1, f"Makefile:{i + 1} ({stmts[k][0]} {stmts[k][1]}): {name(c)}"))
    return frozenset(sel), [w for _, w in sorted(set(why))]


def name(c):
    if c == ALL:
        return "every category"
    return " ".join(n for n, _ in CATEGORIES if n in c) or "nothing"


def changed(base):
    files = set(git("diff", "--name-only", "--no-renames", "-z", base).split("\0"))
    files |= set(git("ls-files", "-z", "--others", "--exclude-standard").split("\0"))
    return sorted(files - {""})


def select(base):
    sel, report = set(), []
    for f in changed(base):
        if f == "Makefile":
            c, why = makefile_diff(base)
            report += why
        else:
            c = pathcats(f)
            if c is None:
                c = ALL
                report.append(f"{f}: placed nowhere, so every category (and the self-test fails: add it to PATHS)")
            else:
                report.append(f"{f}: {name(c)}")
        sel |= c
    return frozenset(sel), report


def portsrc(lines, stmts):
    """The Makefile's PORTSRC, the port's own C that oocheck checks (#68): OO2SRC's files without GAMESRC, read from
    OO2SRC's assignment; and what it can't read there"""
    src = [s for s in stmts if s[0] == "var" and s[1] == "OO2SRC"]
    if not src:
        return [], ["Makefile: no OO2SRC, so PORTSRC can't be read"]
    text = " ".join(lines[src[0][2]:src[0][3] + 1]).replace("\\", " ")
    files, errors = [], []
    for t in ASSIGN.sub("", text, count=1).split():
        if t == "$(GAMESRC)":
            continue
        if "$" in t or "%" in t or "*" in t:
            errors.append(f"Makefile:{src[0][2] + 1}: OO2SRC has {t}, which this can't read as PORTSRC's files")
        else:
            files.append(t)
    return files, errors


def selftest():
    errors = []
    files = (set(git("ls-files", "-z").split("\0")) | set(git("ls-files", "-z", "--others", "--exclude-standard").split("\0"))) - {""}
    if not files:
        errors.append("no files: is this a git checkout?")
    for f in sorted(files):
        if pathcats(f) is None:
            errors.append(f"{f}: placed in no category (add it to PATHS in tools/testmap.py)")
    lines = open("Makefile").read().split("\n")
    _, stmts = statements(lines)
    targets = set()
    for s in stmts:
        if s[0] == "rule":
            targets |= set(s[1].split())
            if rulecats(s[1]) is None:
                errors.append(f"Makefile:{s[2] + 1}: the rule for {s[1]} is in no category (add it to RULES)")
        if s[0] == "other":
            errors.append(f"Makefile:{s[2] + 1}: a statement this can't read: {s[1]}")
    # oocheck checks the port's own C in DOOM.816 (PORTSRC, #68), so a change to any of it must select static
    port, unread = portsrc(lines, stmts)
    errors += unread
    for f in port:
        c = pathcats(f)
        if c is not None and "static" not in c:
            errors.append(f"{f}: in PORTSRC, which oocheck checks, but selects no static (add it to its PATHS entry)")
    for c, ts in CATEGORIES + [SLOW]:
        for t in ts:
            if t not in targets:
                errors.append(f"category {c}: the Makefile has no rule for {t}")
    for e in errors:
        print("testmap: " + e)
    if errors:
        print(f"testmap: self-test FAILED, {len(errors)} problems")
        return 1
    print(f"testmap: self-test passed: {len(files)} files placed, {len(stmts)} Makefile statements read, "
          f"{len(port)} of PORTSRC selecting static, {len(CATEGORIES)} categories")
    return 0


def lock():
    # in the repo's shared git folder, which every worktree sees, and every container that mounts the workspace
    path = os.environ.get("DOOM_GATE_LOCK") or os.path.join(
        os.path.abspath(git("rev-parse", "--git-common-dir").strip()), "oodoom-gate.lock")
    f = open(path, "a+")
    try:
        fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        f.seek(0)
        print(f"testmap: waiting for the lock {path}, held by: {f.read().strip() or 'unknown'}", flush=True)
        fcntl.flock(f, fcntl.LOCK_EX)
    f.seek(0)
    f.truncate()
    f.write(f"pid {os.getpid()}, {os.path.basename(os.getcwd())}, since {time.strftime('%Y-%m-%d %H:%M:%S')}\n")
    f.flush()
    return f  # held until this process ends


def run(make, chosen):
    times = []
    for c, ts in CATEGORIES + [SLOW]:
        if c not in chosen:
            continue
        print(f"testmap: == {c}: make {' '.join(ts)}", flush=True)
        t0 = time.monotonic()
        rc = 0
        if c == "slow":  # the card and the goldens by one make, then the three demos side by side
            rc = subprocess.run([make, *SLOWFIRST]).returncode
            rc = rc or subprocess.run([make, "-j3", *ts]).returncode
            ts = []
        for t in ts:  # one at a time, whatever MAKEFLAGS says: two emulators at once slow each other into timeouts
            rc = rc or subprocess.run([make, t]).returncode
        times.append((c, time.monotonic() - t0))
        if rc:
            summary(times)
            print(f"testmap: {c} FAILED")
            return 1
    summary(times)
    return 0


def summary(times):
    for c, t in times:
        print(f"testmap: {c:<7} {t:7.0f} s")
    print(f"testmap: total   {sum(t for _, t in times):7.0f} s")


def named(words):
    """The categories NAME... choose for --gate; a word that is no name, or slow beside another, ends the run"""
    known = [c for c, _ in CATEGORIES] + ["all", "slow", "none"]
    bad = [w for w in words if w not in known]
    if bad:
        print(f"testmap: no such name: {' '.join(bad)}. A name is one of: {' '.join(known)}. Nothing was run")
        sys.exit(2)
    if len(set(words)) > 1 and ("slow" in words or "none" in words):
        print("testmap: slow and none are each named alone: slow is a run of its own, about as long as a job may "
              "take, and none runs the self-tests only. Nothing was run")
        sys.exit(2)
    if "slow" in words:
        return frozenset(["slow"])
    if "none" in words:
        return NONE
    return ALL if not words or "all" in words else frozenset(words)


def mergebase(argv):
    return argv[0] if argv else git("merge-base", "origin/main", "HEAD").strip()


def main(argv):
    if not argv:
        sys.exit(__doc__)
    mode, rest = argv[0], argv[1:]
    if mode == "--self-test":
        return selftest()
    if mode == "--show":
        sel, report = select(mergebase(rest))
        print("\n".join(report) or "testmap: no changes")
        print(f"testmap: selects {name(sel)}")
        # for the runner's gate: forge.py gate start ... --args "<these>" (every category is also no args at all)
        print(f"names: {'all' if sel == ALL else ' '.join(n for n, _ in CATEGORIES if n in sel) or 'none'}")
        return 0
    if mode == "--check" and rest:
        if selftest():
            return 1
        sel, report = select(mergebase(rest[1:]))
        print("\n".join("testmap: " + r for r in report) or "testmap: no changes from the base")
        if not sel:
            print("testmap: the diff selects no category: nothing to run")
            return 0
        print(f"testmap: selects {name(sel)}")
        held = lock()
        return run(rest[0], sel)
    if mode == "--gate" and rest:
        chosen = named(rest[1:])
        if selftest():
            return 1
        if rest[1:]:
            print(f"testmap: named: {' '.join(rest[1:])}")
            print("testmap: NOT run: working out what the branch changed. It needs the history, which a job's clone "
                  "lacks: python3 -I tools/testmap.py --show at a desk prints the names")
        held = lock()
        print("testmap: == make clean", flush=True)
        if subprocess.run([rest[0], "clean"]).returncode:
            return 1
        if not chosen:
            print("testmap: none: the self-test above, and the gate's own test")
            return subprocess.run([rest[0], "gatetest"]).returncode
        return run(rest[0], chosen)
    sys.exit(__doc__)


sys.exit(main(sys.argv[1:]))
