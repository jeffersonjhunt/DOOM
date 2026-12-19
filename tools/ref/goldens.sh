#!/bin/sh
# goldens.sh: the reference build's per-tic checksums of the WAD's three demos, into OUT/demo1.sum .. demo3.sum.
#
#     tools/ref/goldens.sh REF WAD OUT
#
# REF is the git commit of id's code as imported, unchanged (D1's first commit; tools/ref/REF). It must be in the
# clone: a squash merge or a shallow clone would lose it. The reference build is that code
# with tools/ref/ref.patch (v1.9's version, id's two memory bugs, and zeroed padding after zone blocks, so a
# texture over-read draws the same on every build; nothing else) and the headless I_ layer in host/, compiled and
# run as a 32-bit x86 program in Docker: the platform id's linuxdoom was written for.
#
# The sums come from the WAD's demos: OUT is under build/, never committed.
set -eu
REF=$1 WAD=$2 OUT=$3
test -f "$WAD" || { echo "goldens: no WAD at $WAD: run make wad (docs/BUILD.md)" >&2; exit 1; }
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$W/ref" "$OUT"
git archive "$REF" doom | tar -x -C "$W/ref"
patch -s -p1 -d "$W/ref/doom" < tools/ref/ref.patch
rm "$W/ref/doom/i_video.c" "$W/ref/doom/i_sound.c"
cp host/*.c "$W/ref/doom/"
ln -s "$(cd "$(dirname "$WAD")" && pwd -P)/$(basename "$WAD")" "$W/ref/doom.wad"   # tar -h below follows it: no copy
cat > "$W/ref/run.sh" <<'RUN'
set -e
cd /w/doom
gcc -std=gnu89 -O1 -w -fsigned-char -DNORMALUNIX -DLINUX -o /w/doomref *.c -lm
cd /w
for d in 1 2 3; do
    HOME=/w DOOMSUM=1 DOOMWADDIR=/w /w/doomref -timedemo demo$d > run$d.log 2>&1 || true
    grep '^tic ' run$d.log > demo$d.sum || true
    n=$(grep -c '^tic ' run$d.log || true)
    # The demo must run to its end: -timedemo's last line counts the gametics, one tic line each.
    grep -q "timed $n gametics" run$d.log || { echo "goldens: demo$d stopped early: $(tail -1 run$d.log)" >&2; exit 1; }
done
tar -cf - demo1.sum demo2.sum demo3.sum
RUN
# The image is named by its Dockerfile's hash, so worktrees with different Dockerfiles never share one.
IMG=one-off-doom-ref32:$(sha256sum tools/ref/Dockerfile | cut -c1-12)
docker build -q --platform linux/386 -t "$IMG" tools/ref > /dev/null
tar -ch -C "$W/ref" doom doom.wad run.sh \
    | docker run --rm -i --platform linux/386 "$IMG" sh -c 'mkdir /w && tar -x -C /w && sh /w/run.sh' \
    | tar -x -C "$OUT"
for d in 1 2 3; do
    n=$(wc -l < "$OUT/demo$d.sum")
    test "$n" -gt 0 || { echo "goldens: demo$d gave no tics" >&2; rm -f "$OUT"/demo?.sum; exit 1; }
    echo "goldens: demo$d $n tics"
done
