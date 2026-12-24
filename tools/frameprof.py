"""frameprof: the profile build's lines (P1, #17) as docs/profile.md's table of a scene.

    python3 -I tools/frameprof.py [--doc FILE --scene NAME] [--sdk TEXT] [--trial] LOG

LOG is what a run of the profile build printed (a card test's COM1 transcript, or the host build's output): the
lines src/port/ooprof.c prints with -ooprof, "ooprof start ...", "ooprof frames ..." every N frames, "ooprof end".
The tool sums every frames line and prints the scene's table in Markdown: each part of docs/requirements.md's table,
its time a frame, in milliseconds and the card's cycles, and its share of the frame; then the game logic a tic, the
counting's own cost, and what the views held.

It fails, and writes no table:
  - on no start line, no frames line or no end line (a run cut short, or not the profile build);
  - on a frames line with a field missing, or one it doesn't know;
  - on a frames line whose parts don't add up to its time: each tick of the clock is in one part, so they always do,
    unless a line is cut or misread;
  - on a frames line with "bad" not 0: a frame ended inside a part, or a part was left that was never entered.

With --doc, the table goes into FILE in place of what is between "<!-- frameprof NAME -->" and
"<!-- /frameprof NAME -->", which must be there; --sdk names the SDK in the table's heading, and --trial marks it a
trial, not the profile's figures.
"""
import re
import sys

CPU_HZ = 112500 * 1000 / 11     # the 65816's cycles a second: 10.23 MHz, 112,500 cycles in every 11 ms (oo-2 hw)
PARTS = ["other", "logic", "bsp", "wall", "planes", "sprites", "fillwall", "fillplane", "fillsprite", "2d", "flip",
         "test"]
COUNTS = ["frames", "tics", "time"] + PARTS + ["probes", "pixwall", "pixplane", "pixsprite", "nsprites", "nmonsters",
                                              "nsegs", "nplanes", "bad"]
# The rows of the table: requirements.md's parts, then what isn't one of them
ROWS = [
    ("**Pixel fill: walls, floors, sprites**", ["fillwall", "fillplane", "fillsprite"],
     "the column and span drawers (`src/oo2/draw.s`, `R_DrawSpanLow`)"),
    ("&nbsp;&nbsp;walls", ["fillwall"], "the column drawer, from `R_RenderSegLoop` and masked walls"),
    ("&nbsp;&nbsp;floors, ceilings and sky", ["fillplane"], "the span drawer from `R_MapPlane`; the sky's columns"),
    ("&nbsp;&nbsp;sprites", ["fillsprite"], "the column drawer from `R_DrawMaskedColumn`: things and the weapon"),
    ("**Wall columns: set-up**", ["wall"], "`R_StoreWallRange`, `R_RenderSegLoop` but the fill, masked walls"),
    ("**Planes: spans**", ["planes"], "`R_DrawPlanes`, `R_MakeSpans`, `R_MapPlane` but the fill"),
    ("**BSP and clipping**", ["bsp"], "`R_RenderBSPNode`, `R_AddLine`, the clipping, the view's set-up"),
    ("**Sprites: projection**", ["sprites"], "`R_ProjectSprite`, sorting, `R_DrawSprite`'s clipping"),
    ("**Status bar, HUD**", ["2d"], "`D_Display` but the view and the flip: status bar, HUD, menus, border"),
    ("**The flip**", ["flip"], "`I_FinishUpdate`: the wait for the vertical blank, the card's copy"),
    ("**Game logic**", ["logic"], "`G_Ticker`"),
    ("Other", ["other"], "the loop, input, sound, the wipe"),
    ("Test options", ["test"], "`-oosum`'s checksums, a save's load; the profile's own counts of the view"),
]


class Bad(Exception):
    pass


def lines(path):
    """The ooprof lines of LOG, from COM1's ESC _ strings or plain output"""
    with open(path, "rb") as f:
        text = f.read().decode("latin-1")
    text = re.sub(r"\x1b[_\\]", "\n", text).replace("\r", "\n")
    return [ln.strip() for ln in text.split("\n") if ln.strip().startswith("ooprof ")]


def fields(line):
    w = line.split()[1:]
    if len(w) % 2:
        raise Bad(f"an odd number of words: {line!r}")
    out = {}
    for k, v in zip(w[::2], w[1::2]):
        if not v.isdigit():
            raise Bad(f"{k} is not a count: {line!r}")
        out[k] = int(v)
    return out


def read(path):
    """The start line's figures and the frames lines' sums; Bad on anything wrong"""
    start, end, total, n = None, False, dict.fromkeys(COUNTS, 0), 0
    seen = set()
    for ln in lines(path):
        w = ln.split()
        if w[1] == "start":
            # ooprof start hz H every N skip S cal C T
            m = re.fullmatch(r"ooprof start hz (\d+) every (\d+) skip (\d+) cal (\d+) (\d+)", ln)
            if not m:
                raise Bad(f"a start line it can't read: {ln!r}")
            if start:
                raise Bad("two start lines: two runs in one log")
            start = dict(zip(["hz", "every", "skip", "cal", "caltime"], map(int, m.groups())))
        elif w[1] == "end":
            end = True
        elif w[1] == "frames":
            if not start:
                raise Bad("a frames line before the start line")
            d = fields(ln)
            missing = [k for k in COUNTS if k not in d]
            unknown = [k for k in d if k not in COUNTS]
            if missing or unknown:
                raise Bad(f"a frames line with {'missing ' + ', '.join(missing) if missing else ''}"
                          f"{' and ' if missing and unknown else ''}"
                          f"{'unknown ' + ', '.join(unknown) if unknown else ''}: {ln!r}")
            parts = sum(d[p] for p in PARTS)
            if parts != d["time"]:
                raise Bad(f"the parts add up to {parts}, not the frames' time {d['time']}: {ln!r}")
            if d["bad"]:
                raise Bad(f"{d['bad']} frames ended inside a part, or a part was left never entered: {ln!r}")
            for k in COUNTS:
                total[k] += d[k]
            n += 1
            seen.add(ln)
        else:
            raise Bad(f"a line it doesn't know: {ln!r}")
    if not start:
        raise Bad("no 'ooprof start' line: not the profile build, or run without -ooprof")
    if not n:
        raise Bad("no 'ooprof frames' line: no frame was counted")
    if not end:
        raise Bad("no 'ooprof end' line: the run was cut short")
    return start, total, n


def table(start, t, n, sdk, trial):
    hz = start["hz"]
    card = hz == 1000
    f = t["frames"]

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
        v = sum(t[p] for p in parts)
        share = f"{100 * v / t['time']:.1f}%"
        if card:
            out.append(f"| {name} | {what} | {ms(v):,.1f} | {mcyc(v):.3f} | {share} |")
        else:
            out.append(f"| {name} | {what} | {1000 * ms(v):,.2f} | {share} |")
    if card:
        out.append(f"| **The frame** | the parts' sum: the frame's time | **{ms(t['time']):,.1f}** | "
                   f"**{mcyc(t['time']):.3f}** | 100% |")
    else:
        out.append(f"| **The frame** | the parts' sum: the frame's time | **{1000 * ms(t['time']):,.2f}** | 100% |")
    out.append("")
    probe = start["caltime"] / (2 * start["cal"])        # ticks an entry or exit costs
    over = t["probes"] * probe
    fps = f / (t["time"] / hz) if t["time"] else 0
    unit = "cycles" if card else "µs"
    each = probe / hz * (CPU_HZ if card else 1e6)
    tics = max(t["tics"], 1)
    logic = f"{t['logic'] * 1000 / hz / tics:,.{1 if card else 4}f} ms a tic"
    if card:
        logic += f" ({t['logic'] / hz * CPU_HZ / tics / 1e6:.3f} M cycles)"
    out.append(f"- **Frames a second:** {fps:.2f}; **game logic:** {logic}.")
    if t["test"]:
        bare = t["time"] - t["test"]
        out.append(f"- **Without the test part:** {ms(bare):,.1f} ms a frame, {f / (bare / hz):.2f} frames a second.")
    out.append(f"- **The counting's cost:** {t['probes'] / f:,.0f} entries and exits a frame, each about "
               f"{each:,.{0 if card else 3}f} {unit} (timed at the start: {start['cal']:,} pairs in {start['caltime']:,} of the clock's "
               f"ticks), so about {100 * over / t['time']:.1f}% of the frame is the counting, spread over the parts "
               f"it enters and leaves.")
    pix = [t["pixwall"], t["pixplane"], t["pixsprite"]]
    fill = [t["fillwall"], t["fillplane"], t["fillsprite"]]
    per = []
    for name, p, v in zip(["walls", "floors", "sprites"], pix, fill):
        c = f", {v / hz * CPU_HZ / p:,.0f} cycles each" if card and p else ""
        per.append(f"{name} {p / f:,.0f}{c}")
    out.append(f"- **Pixels drawn a frame** (a low-detail pixel is one, drawn two wide): {'; '.join(per)}. "
               "The cycles a pixel include the counting's own entry and exit for each column or span.")
    out.append(f"- **The views held, a frame:** {t['nsprites'] / f:,.1f} sprites ({t['nmonsters'] / f:,.1f} of them "
               f"monsters, live or dead), {t['nsegs'] / f:,.1f} wall segments drawn, {t['nplanes'] / f:,.1f} planes.")
    out.append(f"- From {n} line{'s' if n != 1 else ''} (one every {start['every']} frames, and one at the end), from the level's frame {start['skip']} on.")
    return "\n".join(out)


def main(argv):
    args = argv[1:]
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
        start, total, n = read(args[0])
    except Bad as e:
        sys.exit(f"frameprof: {args[0]}: {e}")
    out = table(start, total, n, sdk, trial)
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
