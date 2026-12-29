#!/bin/sh
# goldens.sh: the reference build's per-tic checksums of the WAD's three demos, into OUT/demo1.sum .. demo3.sum; each
# level's state as P_SetupLevel leaves it and a tic later, with the first frame, into OUT/levels.sum (2 lines a map,
# "ExMy tic ..."); the frames of the title loop's start, into OUT/title.sum ("page fb F" lines:
# host/i_video_host.c); and each of the ten full-screen pictures alone, into OUT/pages.sum ("oopage NAME fb F").
#
#     tools/ref/goldens.sh REF WAD OUT
#
# REF is the git commit of id's code as imported, unchanged (D1's first commit; tools/ref/REF). It must be in the
# clone: a squash merge or a shallow clone would lose it. The reference build is that code
# with tools/ref/ref.patch (v1.9's version, id's two memory bugs, and zeroed padding after zone blocks, so a
# texture over-read draws the same on every build; nothing else) and the headless I_ layer in host/, compiled and
# run as a 32-bit x86 program in Docker: the platform id's linuxdoom was written for.
#
# In the gate's builder image (tools/builder/Dockerfile) there is no git history and no Docker, and neither is
# needed: DOOM_REF_SRC names a folder holding id's code as doom/ (the same files as REF's), and DOOM_REF_ROOT a
# folder holding that 32-bit machine, where the reference is compiled and run with chroot (as root, which a job is).
#
# The sums come from the WAD's demos: OUT is under build/, never committed.
set -eu
REF=$1 WAD=$2 OUT=$3
test -f "$WAD" || { echo "goldens: no WAD at $WAD: run make wad (docs/BUILD.md)" >&2; exit 1; }
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$W/ref" "$OUT"
if [ -n "${DOOM_REF_SRC:-}" ]; then
    cp -R "$DOOM_REF_SRC/doom" "$W/ref/doom"
else
    git archive "$REF" doom | tar -x -C "$W/ref"
fi
patch -s -p1 -d "$W/ref/doom" < tools/ref/ref.patch
rm "$W/ref/doom/i_video.c" "$W/ref/doom/i_sound.c"
cp host/*.c host/*.h "$W/ref/doom/"
ln -s "$(cd "$(dirname "$WAD")" && pwd -P)/$(basename "$WAD")" "$W/ref/doom.wad"   # tar -h below follows it: no copy
cat > "$W/ref/run.sh" <<'RUN'
set -e
PAGES="TITLEPIC CREDIT HELP1 HELP2 VICTORY2 PFUB1 PFUB2 WIMAP0 WIMAP1 WIMAP2"
cd /w/doom
gcc -std=gnu89 -O1 -w -fsigned-char -DNORMALUNIX -DLINUX -DOO_REF -o /w/doomref *.c -lm
cd /w
for d in 1 2 3; do
    HOME=/w DOOMSUM=1 DOOMWADDIR=/w /w/doomref -timedemo demo$d > run$d.log 2>&1 || true
    grep '^tic ' run$d.log > demo$d.sum || true
    n=$(grep -c '^tic ' run$d.log || true)
    # The demo must run to its end: -timedemo's last line counts the gametics, one tic line each.
    grep -q "timed $n gametics" run$d.log || { echo "goldens: demo$d stopped early: $(tail -1 run$d.log)" >&2; exit 1; }
done
# Each map, -warp'd: its first tic line is the level as P_SetupLevel left it, its second the state a tic later and
# the first frame drawn (host/i_video_host.c).
for e in 1 2 3; do
    for m in 1 2 3 4 5 6 7 8 9; do
        HOME=/w DOOMWADDIR=/w /w/doomref -warp $e $m -oosum -oosingle -ooquit 2 > lv.log 2>&1 || true
        test "$(grep -c '^tic ' lv.log)" -eq 2 || { echo "goldens: E${e}M$m gave no 2 tic lines: $(tail -1 lv.log)" >&2; exit 1; }
        grep '^tic ' lv.log | sed "s/^/E${e}M$m /" >> levels.sum
    done
done
# The title loop's first frames: the last is TITLEPIC, whole (a frame starts after the last one's wipe).
HOME=/w DOOMWADDIR=/w /w/doomref -oosum -ooquit 10 > title.log 2>&1 || true
grep '^page ' title.log > title.sum || { echo "goldens: the title loop drew no page: $(tail -1 title.log)" >&2; exit 1; }
# 00000000 is the checksum before any frame is drawn: the last line must be a page drawn
if tail -1 title.sum | grep -q ' 00000000$'; then echo "goldens: the title loop drew no page in 10 frames" >&2; exit 1; fi
# Every full-screen picture in the WAD, alone (-oopage): DOOM v1.9's ten, each over 64 KB
HOME=/w DOOMWADDIR=/w /w/doomref -oopage $PAGES > pg.log 2>&1 || true
grep '^oopage ' pg.log > pages.sum || true
test "$(wc -l < pages.sum)" -eq 10 || { echo "goldens: -oopage drew $(wc -l < pages.sum) of 10 pages: $(tail -1 pg.log)" >&2; exit 1; }
tar -cf - demo1.sum demo2.sum demo3.sum levels.sum title.sum pages.sum
RUN
if [ -n "${DOOM_REF_ROOT:-}" ]; then
    # The builder image's 32-bit folder: /w inside it is this run's, made new and removed after
    R=${DOOM_REF_ROOT%/}
    test -x "$R/usr/bin/gcc" || { echo "goldens: DOOM_REF_ROOT has no gcc: $R" >&2; exit 1; }
    trap 'rm -rf "$W" "${R:?}/w"' EXIT
    rm -rf "${R:?}/w" && mkdir "$R/w"
    tar -ch -C "$W/ref" doom doom.wad run.sh | tar -x -C "$R/w"
    chroot "$R" sh /w/run.sh | tar -x -C "$OUT"
else
    # The image is named by its Dockerfile's hash, so worktrees with different Dockerfiles never share one.
    IMG=one-off-doom-ref32:$(sha256sum tools/ref/Dockerfile | cut -c1-12)
    docker build -q --platform linux/386 -t "$IMG" tools/ref > /dev/null
    tar -ch -C "$W/ref" doom doom.wad run.sh \
        | docker run --rm -i --platform linux/386 "$IMG" sh -c 'mkdir /w && tar -x -C /w && sh /w/run.sh' \
        | tar -x -C "$OUT"
fi
for d in 1 2 3; do
    n=$(wc -l < "$OUT/demo$d.sum")
    test "$n" -gt 0 || { echo "goldens: demo$d gave no tics" >&2; rm -f "$OUT"/demo?.sum; exit 1; }
    echo "goldens: demo$d $n tics"
done
n=$(wc -l < "$OUT/levels.sum")
test "$n" -eq 54 || { echo "goldens: $n level lines, not 27 levels' 2" >&2; rm -f "$OUT"/*.sum; exit 1; }
echo "goldens: 27 levels; the title: $(tail -1 "$OUT/title.sum"); $(wc -l < "$OUT/pages.sum") pages"

