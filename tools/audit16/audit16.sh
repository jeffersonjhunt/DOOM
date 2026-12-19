#!/bin/sh
# Runs inside the audit16 image, in a copy of the tree: checks each of id's game files for implicit conversions that
# lose bits where an int is 16 bits, as under oocc. oocc itself doesn't warn of these (an int32_t assigned to an int is
# silent). The list goes to stdout; tools/audit16.py compares it with what has been reviewed.
#   audit16.sh SDKINCLUDE FILE...
set -u
inc=$1; shift
# Two passes a file: clang's warnings (conversions, printf formats, comparisons that can't be true), then its syntax
# tree through ast16.py, for what no warning covers. A pass that fails prints "audit16-failed", which audit16.py
# refuses.
for f in "$@"; do
    # -funsigned-char: oocc's char. -fshort-enums: oocc's enums, a byte where their values fit one.
    # -D__fastcall__=: oocc's calling-convention keyword, in the SDK's headers.
    set -- --target=msp430 -funsigned-char -fshort-enums -fsyntax-only -std=gnu89 -ferror-limit=0 \
        -nostdinc -isystem "$inc" -D__fastcall__= -D__OOCC__ -D__OODOS__ -DNORMALUNIX -Idoom -Isrc/compat -Isrc/port
    clang "$@" -Wno-everything -Wconversion -Wno-sign-conversion -Wno-float-conversion -Wformat \
        -Wtautological-constant-out-of-range-compare "$f" 2>&1
    clang "$@" -Wno-everything -Xclang -ast-dump=json "$f" 2>/dev/null | python3 ast16.py 2>ast16.err \
        || { echo "audit16-failed: $f"; cat ast16.err; }
    grep -q '^ast16: checked' ast16.err || echo "audit16-failed: $f (no syntax tree)"
done
exit 0
