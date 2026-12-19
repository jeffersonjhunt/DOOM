"""ooprof: where an OO-2 program's time goes, by sampling its program counter in the SDK's emulator.

    python3 -I tools/ooprof.py SDK CARD PROGRAM.816 PROGRAM.lbl PROGRAM.map 'COMMAND LINE' END [MS] [OUT]

Boots CARD headless, types COMMAND LINE at the shell's prompt, then runs MS milliseconds of machine time at a time
(default 50) and reads the program counter at each stop, until COM1 prints END. A sample is the function it fell in.

OODOS puts each of a program's segments where it chooses, a whole bank or a page in one, so a sample's bank says
nothing by itself. The first samples in each bank read the code around the program counter (the debugger's fetch)
and find the code segment and base that hold those bytes in the .816 file; the link's map then gives the segment's
linked bank, and the labels (ld65 -Ln) the function. A sample outside the program's code is counted as OODOS's.

Prints the flat profile, most samples first: the share, the samples and the function. With OUT, writes the samples
there too, one "BB:AAAA function" a line, and OUT.raw, which given as CARD reports a run again without running it.
"""
import collections
import json
import importlib.machinery
import importlib.util
import os
import re
import struct
import sys

WINDOW = 24     # bytes read at a sample to place its segment
STACK = 48      # bytes of stack read at a sample, to find a library routine's caller
PROBES = 6      # samples a bank's placement is checked against


def load_oo2test(sdk):
    path = os.path.join(sdk, "bin", "oo2-test")
    loader = importlib.machinery.SourceFileLoader("oo2test", path)
    spec = importlib.util.spec_from_loader("oo2test", loader)
    mod = importlib.util.module_from_spec(spec)
    loader.exec_module(mod)
    return mod


def segments(prog):
    """The .816's code segments: (index, alignment, bytes in memory, bytes from the file)."""
    with open(prog, "rb") as f:
        data = f.read()
    if data[:4] != b"O816":
        sys.exit("ooprof: %s is not a .816 program" % prog)
    hlen = struct.unpack_from("<H", data, 4)[0]
    nseg = data[11]
    out = []
    for i in range(nseg):
        kind, _flags, align, _r, mem, flen, foff = struct.unpack_from("<BBBBIII", data, hlen + 16 * i)
        if kind == 1:
            out.append((i, align, mem, data[foff:foff + flen]))
    return out


def relocations(prog):
    """The .816's long relocations: {(segment, offset of the field): target segment}. A JSL's operand in the file is
    its target's offset in the target segment, so with this a call's target is known without running it."""
    with open(prog, "rb") as f:
        data = f.read()
    n, at = struct.unpack_from("<II", data, 20)
    out = {}
    for k in range(n):
        off, seg, kt = struct.unpack_from("<HBB", data, at + 4 * k)
        if kt >> 6 == 3:
            out[(seg, off)] = kt & 0x3F
    return out


def linked_banks(mapfile):
    """Each code bank the map links: {bank: bytes from its start to its last code byte's end}."""
    spans = collections.defaultdict(int)
    with open(mapfile, encoding="latin-1") as f:
        for line in f:
            m = re.match(r"^(STARTUP|CODE\d*|LIBCODE)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})", line)
            if m:
                end = int(m.group(3), 16)
                bank = end >> 16
                spans[bank] = max(spans[bank], (end & 0xFFFF) + 1)
    return spans


def modules(mapfile):
    """Each object file's code in the link, from the map's module list: sorted [(start, end, module)]. The labels name
    only a file's exported functions, so a sample in a static one is named by its file."""
    starts = {}
    with open(mapfile, encoding="latin-1") as f:
        text = f.read()
    for m in re.finditer(r"^(STARTUP|CODE\d*|LIBCODE)\s+([0-9A-F]{6})\s+[0-9A-F]{6}", text, re.M):
        starts[m.group(1)] = int(m.group(2), 16)
    out = []
    mod = None
    for line in text.split("Segment list:")[0].splitlines():
        m = re.match(r"^(\S.*):$", line)
        if m:
            mod = os.path.basename(m.group(1))  # a library's module: oodos.lib(rt816.o)
            continue
        m = re.match(r"^\s+(STARTUP|CODE\d*|LIBCODE)\s+Offs=([0-9A-F]+)\s+Size=([0-9A-F]+)", line)
        if m and mod:
            a = starts[m.group(1)] + int(m.group(2), 16)
            out.append((a, a + int(m.group(3), 16), mod))
    out.sort()
    return out


def name_at(linked, labs, addrs, mods, mstarts):
    """The function at a linked address: its label, or its file's name if the nearest label is in another file"""
    import bisect
    i = bisect.bisect_right(addrs, linked) - 1
    j = bisect.bisect_right(mstarts, linked) - 1
    mod = mods[j] if j >= 0 and mods[j][0] <= linked < mods[j][1] else None
    if i >= 0 and (mod is None or labs[i][0] >= mod[0]):
        return labs[i][1]
    return "%s, a static function" % mod[2] if mod else "?"


def labels(lblfile):
    """The functions' addresses, sorted: [(address, name)]. C functions are _name; the rest are the library's."""
    out = []
    with open(lblfile, encoding="latin-1") as f:
        for line in f:
            p = line.split()
            if len(p) == 3 and p[0] == "al":
                name = p[2].lstrip(".")
                if name.startswith("@") or name.startswith("__"):
                    continue
                out.append((int(p[1], 16), name))
    out.sort()
    return out


def place(windows, segs, spans):
    """The linked bank and base for a runtime bank, from (offset, bytes) windows read there: the code segment and page
    whose file bytes match most of them (relocated operands differ). None if nothing matches well."""
    best = None
    for idx, align, mem, body in segs:
        bases = [0] if align >= 16 else range(0, 0x10000 - mem + 1, 0x100)
        for base in bases:
            hit = tot = 0
            for off, got in windows:
                at = off - base
                if at < 0 or at + len(got) > len(body):
                    tot += len(got)
                    continue
                hit += sum(1 for a, b in zip(body[at:at + len(got)], got) if a == b)
                tot += len(got)
            score = hit / tot if tot else 0
            if best is None or score > best[0]:
                best = (score, idx, mem, base)
    if best is None or best[0] < 0.5:   # a call's relocated operand is 3 bytes in 4: code full of calls matches less
        return None
    _score, _idx, mem, base = best
    # the segment's linked bank: each starts its bank, so its code spans exactly the segment's size
    cands = [b for b, span in spans.items() if span == mem]
    if len(cands) != 1:
        return None
    return cands[0], base


def fetch(m, bank, off, n):
    """n bytes at bank:off, by the debugger's fetch (no side effects)"""
    f = m.command("f %02X:%04X %d" % (bank, off, n))
    hexes = []
    for row in re.findall(rb"^[0-9A-F]{2}:[0-9A-F]{4}  ((?:[0-9A-F]{2} ?)+)", f, re.M):
        hexes += row.split()
    return bytes(int(h, 16) for h in hexes[:n])


def caller(stack, where, linkseg, segbank, bankseg, relocs, labs, addrs, mods, mstarts):
    """The program function that called a library routine, and the routine it called: the first return address on the
    stack that follows a JSL in the program's own code (a JSL pushes the address of its last byte), and that JSL's
    target, from its operand and its relocation. The labels name only exported routines, so a sample in an unexported
    one (oocc's udiv32, after n816_mul32) is named by the one before it; the call says which was called."""
    for i in range(len(stack) - 2):
        lo, hi, bank = stack[i], stack[i + 1], stack[i + 2]
        p = where.get(bank)
        if p is None or p[0] not in linkseg:
            continue
        ret = ((hi << 8) | lo) - p[1]
        body = linkseg[p[0]]
        if 3 <= ret < len(body) and body[ret - 3] == 0x22:
            name = name_at((p[0] << 16) | (ret - 3), labs, addrs, mods, mstarts)
            if name.startswith("_") or name.endswith("static function"):
                called = None
                tgt = relocs.get((bankseg[p[0]], ret - 2))
                if tgt is not None and tgt in segbank:
                    to = (segbank[tgt] << 16) + (body[ret - 2] | (body[ret - 1] << 8) | (body[ret] << 16))
                    called = name_at(to, labs, addrs, mods, mstarts)
                return name, called
    return None, None


def main(argv):
    if len(argv) < 7:
        sys.exit(__doc__)
    sdk, card, prog, lbl, mapfile, line, end = argv[:7]
    ms = int(argv[7]) if len(argv) > 7 else 50
    outpath = argv[8] if len(argv) > 8 else None
    t = load_oo2test(sdk)
    c = t.conf()
    segs = segments(prog)
    spans = linked_banks(mapfile)
    labs = labels(lbl)
    addrs = [a for a, _ in labs]
    mods = modules(mapfile)
    mstarts = [a for a, _e, _m in mods]
    if card.endswith(".raw"):           # an earlier run's samples, read again
        with open(card) as f:
            j = json.load(f)
        ms = j["ms"]
        raw = [(b, o, bytes.fromhex(s)) for b, o, s in j["raw"]]
        windows = {int(b): [(o, bytes.fromhex(g)) for o, g in w] for b, w in j["windows"].items()}
        return report(raw, windows, ms, segs, spans, prog, labs, addrs, mods, mstarts, outpath)

    import shutil
    import tempfile
    tmp = tempfile.mkdtemp(prefix="ooprof.")
    copy = os.path.join(tmp, "card.img")
    shutil.copyfile(card, copy)
    args = [os.path.join(sdk, "bin", "ooe-emulator"), "--machine", os.path.join(sdk, c["MACHINE"]), "--clock", "0",
            "--sd", copy, "--halt", "--timeout", "86400"]
    m = t.Machine(args, 3600)
    m.command("until GAMES:/> ")
    m.command("type " + line + "\\r")
    regs = re.compile(rb"PC=([0-9A-F]{2}):([0-9A-F]{4}).* S=([0-9A-F]{4})")
    raw = []                                    # (bank, offset, the stack's first STACK bytes)
    windows = collections.defaultdict(list)     # bank: [(offset, bytes)]
    start = len(m.out)
    while end.encode() not in m.out[start:]:
        m.command("wait %d" % ms)
        r = m.command("x")
        g = regs.search(r)
        if not g:
            continue
        bank, off, sp = int(g.group(1), 16), int(g.group(2), 16), int(g.group(3), 16)
        raw.append((bank, off, fetch(m, 0, sp + 1, STACK)))
        if len(windows[bank]) < PROBES and off + WINDOW <= 0x10000:
            got = fetch(m, bank, off, WINDOW)
            if len(got) == WINDOW:
                windows[bank].append((off, got))
    m.quit()
    shutil.rmtree(tmp, ignore_errors=True)
    return report(raw, windows, ms, segs, spans, prog, labs, addrs, mods, mstarts, outpath)


def report(raw, windows, ms, segs, spans, prog, labs, addrs, mods, mstarts, outpath):
    """The flat profile, printed; with outpath, the samples written there, and in outpath.raw to be read again"""
    where = {b: place(w, segs, spans) for b, w in windows.items()}
    linkseg = {b: body for _i, _a, mem, body in segs for b, span in spans.items() if span == mem}
    segbank = {i: b for i, _a, mem, _body in segs for b, span in spans.items() if span == mem}
    bankseg = {b: i for i, b in segbank.items()}
    relocs = relocations(prog)
    counts = collections.Counter()
    callers = collections.defaultdict(collections.Counter)
    lines = []
    for bank, off, stack in raw:
        p = where.get(bank)
        if p is None:
            name = "(OODOS or outside the program: bank %02X)" % bank
        else:
            name = name_at((p[0] << 16) | (off - p[1]), labs, addrs, mods, mstarts)
        by = None
        if not name.startswith("_") and not name.startswith("(") and not name.endswith("static function"):
            by, called = caller(stack, where, linkseg, segbank, bankseg, relocs, labs, addrs, mods, mstarts)
            if called and called != name:
                name = "%s (in %s's code)" % (called, name)
            callers[name][by or "?"] += 1
        counts[name] += 1
        lines.append("%02X:%04X %s%s" % (bank, off, name, " <- " + by if by else ""))
    n = len(raw)
    print("ooprof: %d samples, %d ms of machine time apart" % (n, ms))
    for b, p in sorted(where.items()):
        print("ooprof: bank %02X is %s" % (b, "linked bank %02X, base %04X" % p if p else "not the program's code"))
    for name, k in counts.most_common(40):
        print("%6.2f%% %6d  %s" % (100.0 * k / n, k, name))
    for name, k in counts.most_common(40):
        if name in callers:
            print("ooprof: %s's callers: %s" % (name, ", ".join("%s %d" % c for c in callers[name].most_common(8))))
    if outpath:
        with open(outpath, "w") as f:
            f.write("\n".join(lines) + "\n")
        with open(outpath + ".raw", "w") as f:
            json.dump({"ms": ms, "raw": [[b, o, s.hex()] for b, o, s in raw],
                       "windows": {str(b): [[o, g.hex()] for o, g in w] for b, w in windows.items()}}, f)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
