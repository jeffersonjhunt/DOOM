"""oocheck: compiles id's game code and the port's own C with oocc, and fails on what loses bits on the OO-2.

    python3 -I tools/oocheck.py CC65 OUTDIR FLAGS... -- FILE...
    python3 -I tools/oocheck.py --fatal-only CC65 OUTDIR FLAGS... -- FILE...

Each FILE is compiled to OUTDIR/<name>.s with CC65 and FLAGS. It fails (exit 1) on any error, and on the warnings
that mean a value loses bits under oocc, where int is 16 bits and a pointer 24:
  - a shift by 16 or more of an int, which gives 0;
  - a signed constant overflowing;
  - a pointer converted to an int, which loses its bank, or an int to a pointer;
  - a pointer converted to a pointer of another type ("Incompatible pointer conversion"): where an int is 16 bits
    and id's was 32, an int* given for a fixed_t* (dirtybox, #64) reads and writes twice the int's bytes;
  - a comparison oocc finds always true or always false: under oocc an enum (id's boolean too, doomtype.h) is a byte
    where its values fit one, so a test such as animdefs' istexture != -1 can never end;
  - a printf or I_Error format that doesn't fit its argument, or lacks one: %i given a long prints the wrong number (#50).
It fails too on oocc's port32 warnings (-W +port32, from oocc 1.9: a 32-bit value narrowed to 16 bits, or arithmetic
done in 16 bits and then widened; from oocc 1.13, a wider value or a constant out of range stored into a one-byte
enum, #61) at a line the reviewed list (tools/oocheck/reviewed.txt) doesn't account for: each
conversion there was checked to fit (#41). A warning counts as reviewed when its line is a reviewed line of the file
the warning names (a header's, for a warning in a header), or, for a statement over several lines, one of up to three
lines before it in the same statement: none ending in ;, { or }, nor a whole if, while, for or else head, whose
braceless body is the next line and not the head's statement. An entry for a file checked, or for a header, that no
warning matches fails too (stale): the list says only what is true now.
It fails too on a source line that indexes the map's lines or segs directly (lines[i], segs + i, ld - lines): each is
one block over 64 KB on some maps, reached only through LINE, SEG, LINENUM and SEGNUM (r_state.h).
Other warnings are counted, not failed: oocc can't warn of every narrowing (an int32_t assigned to an int is silent),
so this check is a floor, and the demos on the card (D4) are the proof.

With --fatal-only (#68) it applies the rules in the list above (FATAL) and nothing else: no port32, no reviewed list,
no check of lines and segs. The Makefile gives it the port's own C that goes into DOOM.816 (doom/i_main.c, src/oo2,
src/port and host/), with the flags DOOM.816 is built with. That C is written for oocc's 16-bit int, so port32's
narrowings there are meant; an int* given for a fixed_t*, or a format that doesn't fit, is as wrong there as in id's.

    python3 -I tools/oocheck.py --probes FILE...

checks the profile build's probes (P1, src/port/ooprof.h): no PROF_ macro may have a line of its own, but must share
a line with code. Without PROFILE the macros are empty, and DOOM.816 is the same, byte for byte, only if no line moves:
Z_ChangeTag's check prints its __LINE__ (z_zone.h), so a probe on a new line of g_game.c or r_plane.c would change
the build without a word. With this rule a probe never adds a line, in any file, and the check needs no build of
main to compare with. A #define of the macros is not a probe, and src/port/ooprof.c, built only with PROFILE, is not
given to it.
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
    ("incompatible pointer", re.compile(r"Incompatible pointer conversion")),
    ("always true or false", re.compile(r"Result of comparison is always (true|false)")),
    ("format", re.compile(r"Format '[^']*' expects|arguments for format")),
]

PORT32 = re.compile(r"may lose bits|then widened to|to (?:8|16)-bit .* changes it to")
REVIEWED = os.path.join(os.path.dirname(os.path.abspath(__file__)), "oocheck", "reviewed.txt")


def reviewed():
    """{file: the set of its reviewed lines' text}"""
    r = {}
    for l in open(REVIEWED, encoding="utf-8"):
        if l.startswith("#") or "\t" not in l:
            continue
        f, text = l.split("\t")[:2]
        r.setdefault(f, set()).add(" ".join(text.split()))
    return r


def code(line):
    """A line's code, a trailing comment left out and each run of spaces and tabs one space, as the reviewed list
    keeps it (a tab separates the list's fields)"""
    return " ".join(re.sub(r"\s*(/\*.*?\*/|//.*)\s*$", "", line).split())


def head(t):
    """True if t is a whole control head with no body on it: else, or if, while or for (after an else or a }) whose
    parentheses close at the line's end"""
    m = re.match(r"(?:\}\s*)?(?:else\b\s*)?(?:(if|while|for)\s*\()?", t)
    if not m.group(1):
        return re.fullmatch(r"(?:\}\s*)?else", t) is not None
    depth = 1
    for i in range(m.end(), len(t)):
        depth += {"(": 1, ")": -1}.get(t[i], 0)
        if depth == 0:
            return i == len(t) - 1
    return False


def unreviewed(lines, known, matched, sources):
    """The port32 warnings whose line is not on the reviewed list; the entries matched go into matched"""
    out = []
    for l in lines:
        m = re.match(r"(.*?):(\d+): Warning: (.*)", l)
        if not m or not PORT32.search(m.group(3)):
            continue
        w, n = m.group(1), int(m.group(2))
        if w not in sources:
            sources[w] = open(w, encoding="latin-1").read().split("\n")
        src = sources[w]
        # the warning's line, then up to three before it while they continue its statement: not past a line that
        # ends one (;, { or }), nor a whole if, while, for or else head, whose body without braces is the next line
        near = [code(src[n - 1])] if n <= len(src) else []
        for k in range(n - 2, max(-1, n - 5), -1):
            t = code(src[k])
            if not t or t.endswith((";", "{", "}")) or head(t):
                break
            near.append(t)
        hit = [t for t in near if t in known.get(w, ())][:1]
        matched.update((w, t) for t in hit)
        if not hit:
            out.append(l + "  (port32, not on the reviewed list)")
    return out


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


# A probe (src/port/ooprof.h), and what is left of a line when its probes and comments are taken out
PROBE = re.compile(r"\bPROF_[A-Z]+\s*\([^()]*\)\s*;?")


def alone(f):
    """The lines of FILE where a probe has a line of its own: nothing but probes and comments on it"""
    found = []
    for n, l in enumerate(open(f, encoding="latin-1"), 1):
        if l.lstrip().startswith("#") or not PROBE.search(l):
            continue
        if not re.sub(r"/\*.*?\*/|//.*", "", PROBE.sub("", l)).strip():
            found.append("%s:%d: a probe on a line of its own, which moves the lines after it: %s" % (f, n, l.strip()))
    return found


def probes(files):
    found = [l for f in files for l in alone(f)]
    for l in found:
        print("oocheck: " + l)
    print("oocheck --probes: %d files, %d probes on a line of their own" % (len(files), len(found)))
    return 1 if found or not files else 0


def main(argv):
    if argv[1:2] == ["--probes"]:
        return probes(argv[2:])
    fatalonly = argv[1:2] == ["--fatal-only"]
    if fatalonly:
        argv = argv[:1] + argv[2:]
    if "--" not in argv or len(argv) < 5:
        print("usage: oocheck.py [--fatal-only] CC65 OUTDIR FLAGS... -- FILE...", file=sys.stderr)
        return 2
    i = argv.index("--")
    cc, out, flags, files = argv[1], argv[2], argv[3:i], argv[i + 1:]
    if not files:
        print("oocheck: no files", file=sys.stderr)
        return 1
    os.makedirs(out, exist_ok=True)
    tag = "oocheck --fatal-only" if fatalonly else "oocheck"  # one prefix for a pass's lines, failures and summary
    bad, other = 0, Counter()
    known = {} if fatalonly else reviewed()
    matched = set()
    sources = {}
    if not known and not fatalonly:
        print("oocheck: the reviewed list is empty", file=sys.stderr)
        return 1
    for f in files:
        s = os.path.join(out, os.path.basename(f)[:-2] + ".s")
        p = subprocess.run([cc] + flags + ["-o", s, f], capture_output=True, text=True)
        lines = (p.stdout + p.stderr).splitlines()
        errors = [l for l in lines if ": Error:" in l]
        fatal = [l for l in lines if ": Warning:" in l and any(r.search(l) for _, r in FATAL)]
        if not fatalonly:
            fatal += stray(f) + unreviewed(lines, known, matched, sources)
        for l in lines:
            m = re.search(r": Warning: (.*)", l)
            if m and l not in fatal and not PORT32.search(m.group(1)):
                other[re.sub(r"'[^']*'|\d+", "_", m.group(1))] += 1
        if p.returncode or errors or fatal:
            bad += 1
            print("%s: %s: %d errors, %d failing warnings" % (tag, f, len(errors) or (p.returncode != 0), len(fatal)))
            for l in errors + fatal:
                print("   " + l)
    stale = sorted((f, t) for f in known for t in known[f]
                   if (f in files or not f.endswith(".c")) and (f, t) not in matched)
    for f, t in stale:
        print("oocheck: reviewed.txt: %s: matches no warning now (delete it): %s" % (f, t))
    if fatalonly:
        print("%s: %d files, %d failing; other warnings: %d" % (tag, len(files), bad, sum(other.values())))
    else:
        print("oocheck: %d files, %d failing; %d stale reviewed entries; other warnings: %d"
              % (len(files), bad, len(stale), sum(other.values())))
    for w, n in other.most_common(6):
        print("   %5d  %s" % (n, w))
    return 1 if bad or stale else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
