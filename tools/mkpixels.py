"""mkpixels: an oo2-test script that checks the card's screen against a frame the host build drew (D5, #10).

    python3 -I tools/mkpixels.py [--pairs] HOLD.raw OPTIONS N OUT.test [ERROR-LINE...]

HOLD.raw is the host's -oohold file: the frame (320 x 200 palette indexes, 64,000 bytes) and its palette as shown,
through the gamma table (768 bytes). The script starts DOOM on the card with OPTIONS (which must hold -oohold N, so the
card stops at the same frame), waits for "oohold N", and checks the screen at points of the frame.

The card shows the frame doubled (WIDE) in the middle of the 640 x 480 screen: pixel (x, y) at (2x, 2y + 40) to
(2x + 1, 2y + 41). The card's colours are 12-bit, $0RGB, each the top 4 bits of the shown palette's. Each point is
checked at one of its four screen pixels, in turn, and so the doubling is checked too.

A point is used only where its colour differs from each of its four neighbours' (so a picture a pixel off, either
way, fails), and the points chosen differ among themselves as much as the frame allows: one of each colour first, the
colours taken evenly, then more points taken evenly from the rest, which are in colour order (so they spread over the
colours, not necessarily over the frame). A wrong palette entry, offset, pitch or surface fails. Two points of the black bars
above and below are checked too (where the picture's first and last rows would be if it were 20 rows off). This
refuses to write a script with fewer than MINPOINTS points or MINCOLOURS colours: a pixel test that compares nothing
must fail.

--pairs, for a frame in low detail (D6, #11), where each of the view's pixels is drawn twice, side by side, so none
differs from both its left and right neighbours: a point is then a pair, two pixels of one colour whose outer
neighbours, and the four above and below them, differ from it. The points alternate between the pair's left pixel and
its right, so a pair drawn once, or a picture a pixel off either way, fails.

ERROR-LINE: lines put first, such as "fail Error: I_". The prompts are as the card's other tests wait for them.
"""
import sys

POINTS, MINPOINTS, MINCOLOURS = 48, 24, 8
W, H, TOP = 320, 200, 20


def main(argv):
    pairs = argv[:1] == ["--pairs"]
    if pairs:
        argv = argv[1:]
    if len(argv) < 4:
        sys.exit(__doc__)
    raw, options, n, out = argv[0], argv[1], int(argv[2]), argv[3]
    errors = argv[4:]
    data = open(raw, "rb").read()
    if len(data) != W * H + 768:
        sys.exit(f"mkpixels: {raw} is {len(data)} bytes, not {W * H + 768}")
    frame, pal = data[:W * H], data[W * H:]

    def colour(x, y):
        i = frame[y * W + x]
        return "%X%X%X" % (pal[3 * i] >> 4, pal[3 * i + 1] >> 4, pal[3 * i + 2] >> 4)

    # candidates: a point whose colour differs from all four neighbours'; with --pairs, a pair (x, x + 1) whose colour
    # differs from its six
    cand = {}
    for y in range(1, H - 1):
        for x in range(1, W - (2 if pairs else 1)):
            c = colour(x, y)
            if pairs:
                near = ((-1, 0), (2, 0), (0, 1), (0, -1), (1, 1), (1, -1))
                if colour(x + 1, y) != c:
                    continue
            else:
                near = ((1, 0), (-1, 0), (0, 1), (0, -1))
            if all(colour(x + dx, y + dy) != c for dx, dy in near):
                cand.setdefault(c, []).append((x, y))
    # one point of each colour first (the colours spread through the list), then more, spread over the frame
    chosen = []
    colours = sorted(cand)
    for c in colours[:: max(1, -(-len(colours) // POINTS))][:POINTS]:
        pts = cand[c]
        chosen.append((pts[len(pts) // 2], c))
    rest = [(p, c) for c in colours for p in cand[c] if (p, c) not in chosen]
    step = max(1, len(rest) // max(1, POINTS - len(chosen)))
    for p in rest[::step]:
        if len(chosen) >= POINTS:
            break
        chosen.append(p)
    ncol = len({c for _, c in chosen})
    if len(chosen) < MINPOINTS or ncol < MINCOLOURS:
        sys.exit(f"mkpixels: only {len(chosen)} points in {ncol} colours in {raw}: the frame can't be checked")
    chosen.sort(key=lambda pc: (pc[0][1], pc[0][0]))

    lines = [f"# made by tools/mkpixels.py from {raw.split('/')[-1]}: {len(chosen)} points, {ncol} colours",
             "fail stack: overflow"]
    lines += errors
    lines += ["wait SYSTEM:/> ", "sleep 1000", "screen-shows GAMES:/>", f"usb DOOM {options}\\r",
              f"wait oohold {n}", "sleep 200"]
    for k, ((x, y), c) in enumerate(chosen):
        if pairs:
            x += k >> 2 & 1	# the pair's left pixel, then its right
        sx, sy = 2 * x + (k & 1), 2 * (y + TOP) + (k >> 1 & 1)
        lines.append(f"pixel {sx} {sy} {c}")
    lines.append(f"pixel 320 {2 * TOP - 1} 000")	# the bars: black just above and below the picture
    lines.append(f"pixel 320 {2 * (TOP + H)} 000")
    open(out, "w").write("\n".join(lines) + "\n")
    print(f"mkpixels: {out}: {len(chosen)} points, {ncol} colours")


main(sys.argv[1:])
