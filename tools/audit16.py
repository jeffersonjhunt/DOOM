"""audit16: finds where id's game code silently loses bits on the OO-2, where an int is 16 bits.

    python3 -I tools/audit16.py SDKINCLUDE FILE...

oocc warns of a shift past an int's width, but not of a 32-bit value stored in an int. clang does, with -Wconversion,
and its MSP430 target has oocc's widths: int 16 bits, long 32, size_t 16, and (with -funsigned-char) char unsigned.
So the files are checked by clang, in a pinned image (tools/audit16/Dockerfile), for:
  - a 32-bit value stored in a 16-bit int, unsigned or enum (-Wconversion);
  - a printf or I_Error format that doesn't fit its argument (-Wformat): %i given a long prints the wrong number;
  - a comparison that can't be true at 16 bits (-Wtautological-constant-out-of-range-compare);
  - arithmetic done in a 16-bit int and then widened, an explicit cast to a 16-bit int, and int OP= long
    (tools/audit16/ast16.py, from clang's syntax tree).
Each one must be fixed or be listed in tools/audit16/reviewed.txt with the reason the value always fits.

A reviewed entry is the file, the source line's text and the warning, tab-separated, then a reason after "#". Line
numbers aren't used, so an entry survives edits elsewhere in the file. It fails (exit 1) on:
  - any conversion or error not reviewed;
  - a reviewed entry that no longer matches anything (stale);
  - no files checked, or a file clang couldn't read.
"""
import hashlib
import io
import os
import re
import subprocess
import sys
import tarfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DOCKERFILE = os.path.join(HERE, "audit16", "Dockerfile")
REVIEWED = os.path.join(HERE, "audit16", "reviewed.txt")
DIAG = re.compile(r"^(?P<file>[^:\s]+):(?P<line>\d+):\d+: (?P<kind>warning|error|fatal error): (?P<msg>.*)$")


def image():
    tag = "one-off-doom-audit16:" + hashlib.sha256(open(DOCKERFILE, "rb").read()).hexdigest()[:12]
    if subprocess.run(["docker", "image", "inspect", tag], capture_output=True).returncode:
        subprocess.run(["docker", "build", "-q", "-t", tag, "-f", DOCKERFILE, os.path.dirname(DOCKERFILE)],
                       check=True, stdout=subprocess.DEVNULL)
    return tag


def context(sdkinc):
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w") as t:
        for d in ("doom", "src/compat", "src/port"):
            t.add(os.path.join(ROOT, d), d)
        t.add(os.path.join(HERE, "audit16", "audit16.sh"), "audit16.sh")
        t.add(os.path.join(HERE, "audit16", "ast16.py"), "ast16.py")
        t.add(sdkinc, "sdkinc")
    return buf.getvalue()


LONG = re.compile(r"^implicit conversion (?:loses integer precision: |from )'(?:[^']*)'(?: \(aka '(?P<aka>[^']*)'\))?")
TYPES = re.compile(r"'([^']*)'(?: \(aka '([^']*)'\))?")


BUILTIN = {"char", "signed char", "unsigned char", "short", "unsigned short", "int", "unsigned int", "long",
           "unsigned long"}


def widened(msg):
    """True when the conversion loses bits only on the OO-2: a 32-bit value into int or unsigned, which are 32 bits on
    the host; or any value into a boolean or an enum, which oocc makes a byte where its values fit one (doomtype.h;
    -fshort-enums). Narrowing into char, byte or short loses bits on the host too, as id meant, so it isn't this
    audit's business."""
    if msg.startswith("ast16:") or "[-Wformat" in msg or "[-Wtautological" in msg:
        return True  # each of these is about 16 bits by how it is found
    ts = TYPES.findall(msg)
    if len(ts) < 2:
        return True
    dname, daka = ts[1]
    if dname == "boolean" or dname.startswith("enum ") or daka.startswith("enum ") or (not daka and
                                                                                         dname not in BUILTIN):
        return True  # into a boolean or an enum
    src = ts[0][1] or ts[0][0]
    dst = ts[1][1] or ts[1][0]
    if "long" not in src:
        return False
    return dst in ("int", "unsigned int", "boolean") or dst.endswith("_t") and "long" not in dst


def norm(msg):
    """The warning without the values clang quotes, which change with unrelated edits ('changes value from N')."""
    return re.sub(r" changes value from -?\d+ to -?\d+", " changes value", msg)


def main(argv):
    if len(argv) < 3:
        print("usage: audit16.py SDKINCLUDE FILE...", file=sys.stderr)
        return 2
    sdkinc, files = argv[1], [os.path.relpath(os.path.join(ROOT, f), ROOT) if not os.path.isabs(f) else
                              os.path.relpath(f, ROOT) for f in argv[2:]]
    if not files:
        print("audit16: no files", file=sys.stderr)
        return 1
    p = subprocess.run(["docker", "run", "--rm", "-i", image(), "sh", "-c",
                        'mkdir /w && cd /w && tar -xf - && sh audit16.sh sdkinc "$@"', "audit16"] + files,
                       input=context(sdkinc), capture_output=True)
    if p.returncode:
        print("audit16: the audit didn't run:\n" + p.stderr.decode(errors="replace"), file=sys.stderr)
        return 1
    found = {}
    skipped = 0
    out = p.stdout.decode("latin-1").splitlines()
    failed = [l for l in out if l.startswith("audit16-failed")]
    if failed:
        print("audit16: a pass didn't run:\n" + "\n".join(failed), file=sys.stderr)
        return 1
    for raw in out:
        m = DIAG.match(raw)
        if not m:
            continue
        f, kind = m["file"], m["kind"]
        if f.startswith("sdkinc/"):
            try:
                sdkline = open(os.path.join(sdkinc, f[len("sdkinc/"):]), encoding="latin-1").read().splitlines()[
                    int(m["line"]) - 1]
            except (OSError, IndexError):
                sdkline = ""
            if "wchar_t" in sdkline:
                continue  # the SDK checks L"x" as oocc builds it (char), which no other compiler matches
        if kind == "warning" and not widened(m["msg"]):
            skipped += 1
            continue
        try:
            text = open(os.path.join(ROOT, f), encoding="latin-1").read().splitlines()[int(m["line"]) - 1].strip()
        except (OSError, IndexError):
            text = "?"
        key = (f, text, kind + ": " + norm(m["msg"]))
        found.setdefault(key, []).append(int(m["line"]))
    reviewed = {}
    for n, l in enumerate(open(REVIEWED, encoding="latin-1").read().splitlines(), 1):
        if not l.strip() or l.startswith("#"):
            continue
        body, _, why = l.rpartition("\t#")
        parts = body.split("\t")
        if len(parts) < 3 or not why.strip():
            print("audit16: reviewed.txt:%d: want FILE<tab>LINE<tab>WARNING<tab># reason" % n, file=sys.stderr)
            return 1
        # the line's own text may hold tabs: the file is the first field, the warning the last
        reviewed[(parts[0], "\t".join(parts[1:-1]).strip(), parts[-1])] = n
    new = [k for k in found if k not in reviewed]
    stale = [k for k in reviewed if k not in found]
    for f, text, w in sorted(new):
        print("audit16: %s:%s: %s\n    %s" % (f, ",".join(map(str, found[(f, text, w)])), w, text))
    for k in stale:
        print("audit16: reviewed.txt:%d matches nothing now: %s" % (reviewed[k], " | ".join(k)))
    print("audit16: %d files, %d conversions: %d reviewed, %d not; %d stale entries; %d narrowings into a byte, a char"
          " or a short, as on the host, left out" % (len(files), len(found), len(found) - len(new), len(new), len(stale),
                                                    skipped))
    return 1 if new or stale else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
