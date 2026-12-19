"""oocheck: compiles id's game code with oocc, and fails on what loses bits on the OO-2.

    python3 -I tools/oocheck.py CC65 OUTDIR FLAGS... -- FILE...

Each FILE is compiled to OUTDIR/<name>.s with CC65 and FLAGS. It fails (exit 1) on any error, and on the warnings
that mean a value loses bits under oocc, where int is 16 bits and a pointer 24:
  - a shift by 16 or more of an int, which gives 0;
  - a signed constant overflowing;
  - a pointer converted to an int, which loses its bank, or an int to a pointer;
  - a comparison oocc finds always true or always false: under oocc an enum (id's boolean too, doomtype.h) is a byte
    where its values fit one, so a test such as animdefs' istexture != -1 can never end.
It fails too on a source line that indexes the map's lines or segs directly (lines[i], segs + i, ld - lines): each is
one block over 64 KB on some maps, reached only through LINE, SEG, LINENUM and SEGNUM (r_state.h).
Other warnings are counted, not failed: oocc can't warn of every narrowing (an int32_t assigned to an int is silent),
so this check is a floor, and the demos on the card (D4) are the proof.
"""
import os
import re
import subprocess
import sys
from collections import Counter

FATAL = [
    ("shift >= width", re.compile(r"Shift count \d+ >= width")),
    ("constant overflow", re.compile(r"Signed integer constant overflow")),
    ("pointer to int", re.compile(r"loses its bank|Converting pointer to integer")),
    ("int to pointer", re.compile(r"Converting integer to pointer")),
    ("always true or false", re.compile(r"Result of comparison is always (true|false)")),
]

# lines[ or segs[, lines + or segs +, &, - or + before either, or either assigned to a pointer (li = lines;): not a
# struct's member (sec->lines[i]), not a longer name
# and = lines; (id's li = lines; ... li++), or + lines
STRAY = re.compile(r"(?:^|[^>.\w])(?:lines|segs)\s*[\[+]|[-&+]\s*(?:lines|segs)\b|=\s*(?:lines|segs)\s*[;,)]")


def stray(f):
    """The lines of FILE that index lines or segs directly, comments left out."""
    found = []
    for n, l in enumerate(open(f, encoding="latin-1"), 1):
        code = re.sub(r"/\*.*?\*/|//.*", "", l)
        if STRAY.search(code):
            found.append("%s:%d: indexes lines or segs directly: %s" % (f, n, l.strip()))
    return found


def main(argv):
    if "--" not in argv or len(argv) < 5:
        print("usage: oocheck.py CC65 OUTDIR FLAGS... -- FILE...", file=sys.stderr)
        return 2
    i = argv.index("--")
    cc, out, flags, files = argv[1], argv[2], argv[3:i], argv[i + 1:]
    if not files:
        print("oocheck: no files", file=sys.stderr)
        return 1
    os.makedirs(out, exist_ok=True)
    bad, other = 0, Counter()
    for f in files:
        s = os.path.join(out, os.path.basename(f)[:-2] + ".s")
        p = subprocess.run([cc] + flags + ["-o", s, f], capture_output=True, text=True)
        lines = (p.stdout + p.stderr).splitlines()
        errors = [l for l in lines if ": Error:" in l]
        fatal = [l for l in lines if ": Warning:" in l and any(r.search(l) for _, r in FATAL)] + stray(f)
        for l in lines:
            m = re.search(r": Warning: (.*)", l)
            if m and l not in fatal:
                other[re.sub(r"'[^']*'|\d+", "_", m.group(1))] += 1
        if p.returncode or errors or fatal:
            bad += 1
            print("oocheck: %s: %d errors, %d lost-bits warnings" % (f, len(errors) or (p.returncode != 0), len(fatal)))
            for l in errors + fatal:
                print("   " + l)
    print("oocheck: %d files, %d failing; other warnings: %d" % (len(files), bad, sum(other.values())))
    for w, n in other.most_common(6):
        print("   %5d  %s" % (n, w))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
