"""frameprof: the profile build's lines (P1, #17) as docs/profile.md's table of a scene.

    python3 -I tools/frameprof.py [--doc FILE --scene NAME] [--sdk TEXT] [--trial] LOG

    python3 -I tools/frameprof.py --self-test FIXTURE

LOG is what a run of the profile build printed (a card test's COM1 transcript, or the host build's output): the
lines src/port/ooprof.c prints with -ooprof, "ooprof start ...", "ooprof frames ..." every N frames, "ooprof end ...".
The tool sums every frames line and prints the scene's table in Markdown: each part of docs/requirements.md's table,
its time a frame, in milliseconds and the card's cycles, and its share of the frame; then the game logic a tic, the
counting's own cost, and what the views held.

The figures are net of the counting's own cost. The start line says what a fill call's entry and exit cost, measured
as the draw code makes them (src/port/ooprof.c, Options), split between the fill and the part it is called from;
each fill's calls times that cost are taken off the fill and off its part (walls' off wall set-up, floors' and the
sky's off planes, sprites' off sprite projection), and shown in a row of their own, so the rows still add up to the
frame. The cycles a pixel are net. The other entries and exits, a few dozen a frame, are not taken off: the table says
about how much they are.

Frames with a melt wipe in them (a level's load, a game loaded) are left out by the profile build, which counts them
in each line's "melts"; the table says how many.

It fails, and writes no table:
  - on no start line, no frames line or no end line (a run cut short, or not the profile build), or no frame counted;
  - on a frames line with a field missing, or one it doesn't know;
  - on a frames line whose parts don't add up to its time: each tick of the clock is in one part, so they always do,
    unless a line is cut or misread;
  - on lines that don't add up to the end line's totals (lines, frames, melts, time): a line lost;
  - on a frames line with "bad" not 0 (a frame ended inside a part, or a part was left that was never entered), or
    "badfill" not 0 (a fill entered from a part that has none: src/port/ooprof.c, Fill);
  - on a part left below 0 when the counting's cost is taken off: the start line's cost is wrong.

--self-test reads FIXTURE (test/frameprof.log), a small log that must pass, then the same log with each kind of fault
put in, each of which must fail with its own message.

With --doc, the table goes into FILE in place of what is between "<!-- frameprof NAME -->" and
"<!-- /frameprof NAME -->", which must be there; --sdk names the SDK in the table's heading, and --trial marks it a
trial, not the profile's figures.
"""
import re
import sys

CPU_HZ = 112500 * 1000 / 11     # the 65816's cycles a second: 10.23 MHz, 112,500 cycles in every 11 ms (oo-2 hw)
PARTS = ["other", "logic", "bsp", "wall", "planes", "sprites", "fillwall", "fillplane", "fillsky", "fillsprite", "2d",
         "flip", "test", "input", "wait", "sfx", "music"]     # the last four: P1's other, split (P3b, #73)
# Each fill: its name in the counts, the part it is called from, and which of the start line's costs is its own
FILLS = [("wall", "wall", "col"), ("plane", "planes", "span"), ("sky", "planes", "col"), ("sprite", "sprites", "col")]
COUNTS = (["frames", "melts", "tics", "time"] + PARTS + ["probes"] + ["call" + f for f, _, _ in FILLS]
          + ["pix" + f for f, _, _ in FILLS] + ["nsprites", "nmonsters", "nsegs", "nplanes", "bad", "badfill"])
END = ["lines", "frames", "melts", "time"]
# The rows of the table: requirements.md's parts, then what isn't one of them
ROWS = [
    ("**Pixel fill: walls, floors, sky, sprites**", ["fillwall", "fillplane", "fillsky", "fillsprite"],
     "the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`)"),
    ("&nbsp;&nbsp;walls", ["fillwall"], "the column drawer, from `R_RenderSegLoop` and masked walls"),
    ("&nbsp;&nbsp;floors and ceilings", ["fillplane"], "the span drawer, from `R_MapPlane`"),
    ("&nbsp;&nbsp;sky", ["fillsky"], "the column drawer, from `R_DrawPlanes`' sky"),
    ("&nbsp;&nbsp;sprites", ["fillsprite"], "the column drawer from `R_DrawMaskedColumn`: things and the weapon"),
    ("**Wall columns: set-up**", ["wall"], "`R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls"),
    ("**Planes: spans**", ["planes"], "`R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill"),
    ("**BSP and clipping**", ["bsp"], "`R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up"),
    ("**Sprites: projection**", ["sprites"], "`R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping"),
    ("**Status bar, HUD**", ["2d"], "`D_Display` but the view and the flip: status bar, HUD, menus, border"),
    ("**The flip**", ["flip"], "`I_FinishUpdate`: the wait for the vertical blank, the card's copy"),
    ("**Game logic**", ["logic"], "`G_Ticker`"),
    ("**Other: the loop, input, sound**", ["other", "input", "wait", "sfx", "music"],
     "the main loop but the parts above: P1's \"other\", split (P3b)"),
    ("&nbsp;&nbsp;the loop's own", ["other"], "`I_StartFrame`, `M_Ticker`, the demo's advance, `NetUpdate`'s clock"),
    ("&nbsp;&nbsp;input", ["input"], "`I_StartTic`, `D_ProcessEvents`, `G_BuildTiccmd`, but the two below"),
    ("&nbsp;&nbsp;the pacing's wait", ["wait"], "`I_StartTic`'s wait for the next tic's time (none in `-timedemo`)"),
    ("&nbsp;&nbsp;sound effects", ["sfx"], "`S_UpdateSounds`: the effects' positions and ends"),
    ("&nbsp;&nbsp;music", ["music"], "the music's feeding: `Pace` and its loads (`SND_FLOAD`), from `I_SubmitSound` "
     "and the card's NEED"),
    ("Test options", ["test"], "`-oosum`'s checksums, a save's load; the profile's own counts of the view"),
    ("The counting", ["counting"], "the fill calls' entries and exits, taken off the parts above"),
]


class Bad(Exception):
    pass


def lines(text):
    """The ooprof lines of a log, from COM1's ESC _ strings or plain output"""
    text = re.sub(r"\x1b[_\\]", "\n", text).replace("\r", "\n")
    return [ln.strip() for ln in text.split("\n") if ln.strip().startswith("ooprof ")]


def fields(line, want, skip):
    """A line's counts, its words from the skip-th on in pairs, which must be want's"""
    w = line.split()[skip:]
    if len(w) % 2:
        raise Bad(f"an odd number of words: {line!r}")
    out = {}
    for k, v in zip(w[::2], w[1::2]):
        if not v.isdigit():
            raise Bad(f"{k} is not a count: {line!r}")
        out[k] = int(v)
    missing = [k for k in want if k not in out]
    unknown = [k for k in out if k not in want]
    if missing or unknown:
        raise Bad(f"a line with {'missing ' + ', '.join(missing) if missing else ''}"
                  f"{' and ' if missing and unknown else ''}"
                  f"{'unknown ' + ', '.join(unknown) if unknown else ''}: {line!r}")
    return out


START = re.compile(r"ooprof start hz (\d+) every (\d+) skip (\d+) cal (\d+) colfill (\d+) colpart (\d+) "
                   r"spanfill (\d+) spanpart (\d+)")


def read(text):
    """The start line's figures, the frames lines' sums and their count; Bad on anything wrong"""
    start, end, total, n = None, None, dict.fromkeys(COUNTS, 0), 0
    for ln in lines(text):
        w = ln.split()
        if w[1] == "start":
            m = START.fullmatch(ln)
            if not m:
                raise Bad(f"a start line it can't read: {ln!r}")
            if start:
                raise Bad("two start lines: two runs in one log")
            start = dict(zip(["hz", "every", "skip", "cal", "colfill", "colpart", "spanfill", "spanpart"],
                             map(int, m.groups())))
            if not start["cal"]:
                raise Bad(f"a start line with no calls timed: {ln!r}")
        elif w[1] == "end":
            if end:
                raise Bad("two end lines")
            end = fields(ln, END, 2)
        elif w[1] == "frames":
            if not start:
                raise Bad("a frames line before the start line")
            if end:
                raise Bad("a frames line after the end line")
            d = fields(ln, COUNTS, 1)
            parts = sum(d[p] for p in PARTS)
            if parts != d["time"]:
                raise Bad(f"the parts add up to {parts}, not the frames' time {d['time']}: {ln!r}")
            if d["bad"]:
                raise Bad(f"{d['bad']} frames ended inside a part, or a part was left never entered: {ln!r}")
            if d["badfill"]:
                raise Bad(f"{d['badfill']} fill calls from a part with no fill of its own: {ln!r}")
            for k in COUNTS:
                total[k] += d[k]
            n += 1
        else:
            raise Bad(f"a line it doesn't know: {ln!r}")
    if not start:
        raise Bad("no 'ooprof start' line: not the profile build, or run without -ooprof")
    if not n:
        raise Bad("no 'ooprof frames' line: no frame was counted")
    if not end:
        raise Bad("no 'ooprof end' line: the run was cut short")
    got = {"lines": n, "frames": total["frames"], "melts": total["melts"], "time": total["time"]}
    lost = [f"{k} {got[k]}, not {end[k]}" for k in END if got[k] != end[k]]
    if lost:
        raise Bad(f"the frames lines don't add up to the end line ({'; '.join(lost)}): a line lost or cut")
    if not total["frames"]:
        raise Bad("no frame counted: every frame had a melt")
    return start, total, n


def net(start, t):
    """Each part's ticks net of the fill calls' cost, and that cost as the part "counting"; they add up to the time"""
    out = {p: float(t[p]) for p in PARTS}
    out["counting"] = 0.0
    for f, parent, kind in FILLS:
        calls = t["call" + f]
        infill = calls * start[kind + "fill"] / start["cal"]
        inpart = calls * start[kind + "part"] / start["cal"]
        out["fill" + f] -= infill
        out[parent] -= inpart
        out["counting"] += infill + inpart
    low = [f"{p} {v:,.0f}" for p, v in out.items() if v < -0.5]
    if low:
        raise Bad(f"parts below 0 with the counting's cost taken off ({', '.join(low)}): the start line's cost is wrong")
    if abs(sum(out.values()) - t["time"]) > 1e-6 * max(t["time"], 1):
        raise Bad("the net parts don't add up to the time")         # arithmetic, not data: can't happen
    return out


def table(start, t, n, sdk, trial):
    hz = start["hz"]
    card = hz == 1000
    f = t["frames"]
    v = net(start, t)

    def ms(ticks):
        return ticks * 1000 / hz / f

    def mcyc(ticks):
        return ticks / hz * CPU_HZ / f / 1e6

    out = []
    head = f"{f:,} frames, {t['tics']:,} tics{f', SDK {sdk}' if sdk else ''}"
    if trial:
        head += "; **a trial, not P1's figures**"
    if not card:
        head += "; **the host's clock**: microseconds of this machine, not the card's cycles"
    out.append(f"*{head}.*")
    out.append("")
    if card:
        out.append("| Part of the frame | What | ms a frame | M cycles a frame | Share |")
        out.append("| --- | --- | ---: | ---: | ---: |")
    else:
        out.append("| Part of the frame | What | µs a frame | Share |")
        out.append("| --- | --- | ---: | ---: |")
    for name, parts, what in ROWS:
        x = sum(v[p] for p in parts)
        share = f"{100 * x / t['time']:.1f}%"
        if card:
            out.append(f"| {name} | {what} | {ms(x):,.1f} | {mcyc(x):.3f} | {share} |")
        else:
            out.append(f"| {name} | {what} | {1000 * ms(x):,.2f} | {share} |")
    if card:
        out.append(f"| **The frame** | the rows' sum: the frame's time | **{ms(t['time']):,.1f}** | "
                   f"**{mcyc(t['time']):.3f}** | 100% |")
    else:
        out.append(f"| **The frame** | the rows' sum: the frame's time | **{1000 * ms(t['time']):,.2f}** | 100% |")
    out.append("")
    fps = f / (t["time"] / hz)
    unit = "cycles" if card else "µs"
    scale = CPU_HZ if card else 1e6

    def each(ticks):
        return f"{ticks / start['cal'] / hz * scale:,.{0 if card else 3}f}"

    tics = max(t["tics"], 1)
    logic = f"{v['logic'] * 1000 / hz / tics:,.{1 if card else 4}f} ms a tic"
    if card:
        logic += f" ({v['logic'] / hz * CPU_HZ / tics / 1e6:.3f} M cycles)"
    out.append(f"- **Frames a second:** {fps:.2f}; **game logic:** {logic}. The frame's time is the profile build's, "
               "the counting in it.")
    rest = t["time"] - t["test"] - v["counting"]
    out.append(f"- **Without the test part and the counting:** {ms(rest):,.1f} ms a frame, {f / (rest / hz):.2f} "
               "frames a second.")
    calls = sum(t["call" + x] for x, _, _ in FILLS)
    other = t["probes"] - 2 * calls
    pair = (start["colfill"] + start["colpart"]) / start["cal"] / 2      # an entry or exit, about
    out.append(f"- **The counting's cost, taken off:** {calls / f:,.0f} fill calls a frame, each column's entry and "
               f"exit {each(start['colfill'] + start['colpart'])} {unit} ({each(start['colfill'])} in the fill, "
               f"{each(start['colpart'])} in its part) and each span's {each(start['spanfill'] + start['spanpart'])} "
               f"({each(start['spanfill'])}, {each(start['spanpart'])}), timed at the start over {start['cal']:,} calls "
               f"of each: {100 * v['counting'] / t['time']:.1f}% of the frame. **Not taken off:** the other "
               f"{other / f:,.0f} entries and exits a frame, about {100 * other * pair / t['time']:.1f}% of it, in the "
               "parts they enter and leave.")
    per = []
    for name, x in [("walls", "wall"), ("floors and ceilings", "plane"), ("sky", "sky"), ("sprites", "sprite")]:
        p = t["pix" + x]
        c = f", {v['fill' + x] / hz * CPU_HZ / p:,.0f} cycles each" if card and p else ""
        per.append(f"{name} {p / f:,.0f}{c}")
    out.append(f"- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): {'; '.join(per)}. "
               "The cycles a pixel are net of the counting.")
    out.append(f"- **The views held, a frame:** {t['nsprites'] / f:,.1f} sprites ({t['nmonsters'] / f:,.1f} of them "
               f"monsters, live or dead), {t['nsegs'] / f:,.1f} wall segments drawn, {t['nplanes'] / f:,.1f} planes.")
    melts = f"; {t['melts']} frame{'s' if t['melts'] != 1 else ''} with a melt wipe left out" if t["melts"] else ""
    out.append(f"- From {n} line{'s' if n != 1 else ''} (one every {start['every']} frames, and one at the end), "
               f"from the first level's frame {start['skip']} on{melts}.")
    return "\n".join(out)


# The self-test's faults: what each does to the fixture's text, and what the message must say
def _cut(text, word):
    """text without its first line that starts with ooprof WORD"""
    out = text.split("\n")
    i = next(i for i, ln in enumerate(out) if ln.startswith("ooprof " + word))
    return "\n".join(out[:i] + out[i + 1:])


def _sub(text, old, new):
    assert old in text, old
    return text.replace(old, new, 1)


def _frames(text, fn):
    """text with fn applied to its first frames line's fields"""
    out = text.split("\n")
    i = next(i for i, ln in enumerate(out) if ln.startswith("ooprof frames"))
    w = out[i].split()
    out[i] = " ".join(w[:1] + fn(w[1:]))
    return "\n".join(out)


def _set(k, v):
    def fn(w):
        w = list(w)
        w[w.index(k) + 1] = str(v)
        return w
    return fn


def _drop(k):
    def fn(w):
        i = w.index(k)
        return w[:i] + w[i + 2:]
    return fn


def _bump(k):
    def fn(w):
        w = list(w)
        w[w.index(k) + 1] = str(int(w[w.index(k) + 1]) + 1)
        return w
    return fn


FAULTS = [
    ("a frames line lost", lambda s: _cut(s, "frames"), "don't add up to the end line"),
    ("no end line", lambda s: _cut(s, "end"), "no 'ooprof end' line"),
    ("no start line", lambda s: _cut(s, "start"), "a frames line before the start line"),
    ("no frames line", lambda s: "\n".join(ln for ln in s.split("\n") if not ln.startswith("ooprof frames")),
     "no 'ooprof frames' line"),
    ("an empty log", lambda s: "", "no 'ooprof start' line"),
    ("a part missing", lambda s: _frames(s, _drop("fillsky")), "missing fillsky"),
    ("a part of other's split missing", lambda s: _frames(s, _drop("music")), "missing music"),
    ("a field unknown", lambda s: _frames(s, lambda w: w + ["extra", "1"]), "unknown extra"),
    ("parts that don't add up", lambda s: _frames(s, _bump("bsp")), "the parts add up to"),
    ("a frame ended inside a part", lambda s: _frames(s, _set("bad", 1)), "frames ended inside a part"),
    ("a bad fill", lambda s: _frames(s, _set("badfill", 2)), "fill calls from a part with no fill"),
    ("a melt not in the end line", lambda s: _frames(s, _bump("melts")), "melts"),
    ("a start line cut", lambda s: _sub(s, " spanpart", " spanparts"), "a start line it can't read"),
    ("a cost too big", lambda s: _sub(s, "colfill ", "colfill 9"), "parts below 0"),
    ("two runs", lambda s: s + s, "two start lines"),
]


def selftest(path):
    with open(path, encoding="latin-1") as f:
        good = f.read()
    start, total, n = read(good)
    out = table(start, total, n, None, True)
    assert total["melts"], "the fixture has a melt in it"
    assert "with a melt wipe left out" in out, out
    v = net(start, total)
    assert v["counting"] > 0 and abs(sum(v.values()) - total["time"]) < 1e-6
    fails = 0
    for name, fault, want in FAULTS:
        try:
            read(fault(good)) if "cost" not in name else net(*read(fault(good))[:2])
        except Bad as e:
            if want in str(e):
                continue
            print(f"frameprof self-test: {name}: failed with the wrong message: {e}")
        else:
            print(f"frameprof self-test: {name}: passed, but must fail")
        fails += 1
    if fails:
        return 1
    print(f"frameprof self-test: the fixture passes ({n} lines, {total['frames']} frames, {total['melts']} melt "
          f"left out), and its {len(FAULTS)} faults each fail")
    return 0


def main(argv):
    args = argv[1:]
    if len(args) == 2 and args[0] == "--self-test":
        return selftest(args[1])
    doc = scene = sdk = None
    trial = False
    while args and args[0].startswith("--"):
        a = args.pop(0)
        if a == "--trial":
            trial = True
        elif a in ("--doc", "--scene", "--sdk") and args:
            v = args.pop(0)
            if a == "--doc":
                doc = v
            elif a == "--scene":
                scene = v
            else:
                sdk = v
        else:
            sys.exit(__doc__)
    if len(args) != 1 or (doc is None) != (scene is None):
        sys.exit(__doc__)
    try:
        with open(args[0], "rb") as f:
            text = f.read().decode("latin-1")
        start, total, n = read(text)
        out = table(start, total, n, sdk, trial)
    except Bad as e:
        sys.exit(f"frameprof: {args[0]}: {e}")
    print(out)
    if doc:
        with open(doc, encoding="utf-8") as f:
            text = f.read()
        a, b = f"<!-- frameprof {scene} -->", f"<!-- /frameprof {scene} -->"
        i, j = text.find(a), text.find(b)
        if i < 0 or j < i:
            sys.exit(f"frameprof: {doc} has no {a} ... {b}")
        text = text[:i + len(a)] + "\n" + out + "\n" + text[j:]
        with open(doc, "w", encoding="utf-8") as f:
            f.write(text)
        print(f"frameprof: {doc}: {scene} written")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
