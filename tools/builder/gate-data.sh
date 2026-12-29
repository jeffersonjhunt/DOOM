#!/bin/sh
# The WAD, fetched into the builder image when it is built, as docs/BUILD.md ("The WAD") tells anyone to supply
# their own: from an address held in a private setting, then the size and MD5 check. Run by one RUN of
# tools/builder/Dockerfile, which mounts the three settings as files under /run/secrets for that RUN alone:
#
#   sh gate-data.sh fetch|skip DEST
#
# THE WAD IS NEVER PUBLISHED (CLAUDE.md), and its address names a private place: nothing here prints an address.
# The fetch's output is thrown away, there is no `set -x`, and a failure says which entry by its number in
# GATE_DATA and nothing more. The key is given to the client through this process's environment: it is in no
# argument, no file and no layer.
#
# GATE_DATA is text in the fleet's list form, one entry a line. Blank lines and lines starting with `#` are
# skipped, anywhere (the first line is such a comment, with the data's version word):
#
#   <address><TAB><destination, relative to DEST>
#
# Exactly one tab separates the two; spaces around each side are trimmed. A line with no tab, or more than one,
# is refused. Here the list has one entry: the WAD's address, and the destination DOOM.WAD. Any other
# destination is refused, and so is an address ending in / (a folder): this step puts one file in one place.
#
# What was fetched is then checked by wadcheck.py, beside this file in the image (tools/wadcheck.py): the size
# and MD5 the README gives. Another file fails the build and is not kept.
#
# skip (a desk try: `docker build --build-arg PRIVATE_DATA=skip`) fetches nothing and says so; such an image has
# no WAD, and a test that needs it fails until one is put at private/DOOM.WAD.
set -eu
mode=${1:?fetch or skip} dest=${2:?the data folder}
here=$(dirname "$0")
fail() { echo "data: $*" >&2; exit 1; }

case $mode in
skip) echo "data: skipped (PRIVATE_DATA=skip): this image has no WAD"; exit 0 ;;
fetch) ;;
*) fail "PRIVATE_DATA is fetch or skip" ;;
esac
for s in GATE_DATA CI_DATA_KEY_ID CI_DATA_KEY; do
    [ -s "/run/secrets/$s" ] ||
        fail "the build was not given $s (the repository's variable GATE_DATA and its two secrets; a desk try: --build-arg PRIVATE_DATA=skip)"
done
AWS_ACCESS_KEY_ID=$(cat /run/secrets/CI_DATA_KEY_ID)
AWS_SECRET_ACCESS_KEY=$(cat /run/secrets/CI_DATA_KEY)
export AWS_ACCESS_KEY_ID AWS_SECRET_ACCESS_KEY AWS_DEFAULT_REGION=us-east-1 AWS_EC2_METADATA_DISABLED=true
work=$(mktemp -d) # the client's own files and the fetch before its check: outside DEST, gone with this RUN
HOME=$work
export HOME

n=0
tab=$(printf '\t')
trim() { printf '%s' "$1" | sed 's/^ *//; s/ *$//'; }
tr -d '\r' </run/secrets/GATE_DATA >"$work/entries"
while IFS= read -r line || [ -n "$line" ]; do
    case $(printf '%s' "$line" | tr -d " $tab") in '' | '#'*) continue ;; esac
    n=$((n + 1))
    case $line in
    *"$tab"*"$tab"*) fail "entry $n: more than one tab (an entry is an address, one tab, a destination)" ;;
    *"$tab"*) ;;
    *) fail "entry $n: no tab (an entry is an address, one tab, a destination)" ;;
    esac
    addr=$(trim "${line%%"$tab"*}")
    to=$(trim "${line#*"$tab"}")
    case $addr in s3://?*) ;; *) fail "entry $n: what is before the tab is not an address" ;; esac
    case $addr in */) fail "entry $n: its address is a folder; the WAD is one object" ;; esac
    [ "$to" = DOOM.WAD ] ||
        fail "entry $n: its destination is not DOOM.WAD, the one file this image takes (docs/BUILD.md, The WAD)"
    [ ! -e "$dest/DOOM.WAD" ] || fail "entry $n: DOOM.WAD is named twice"
    aws s3 cp --only-show-errors --no-progress "$addr" "$work/DOOM.WAD" >/dev/null 2>&1 ||
        fail "entry $n: the fetch failed (the client's exit $?)"
    [ -s "$work/DOOM.WAD" ] || fail "entry $n: nothing was fetched"
    # wadcheck says the size and MD5 it found and those it wants, and no address
    python3 -I "$here/wadcheck.py" "$work/DOOM.WAD" || fail "entry $n: what was fetched is not the WAD"
    mkdir -p "$dest"
    mv "$work/DOOM.WAD" "$dest/DOOM.WAD"
done <"$work/entries"
[ "$n" -gt 0 ] || fail "GATE_DATA has no entry"
echo "data: the WAD was fetched and checked"
