#!/bin/sh
# Runs inside the audit16 image, in a copy of the tree: checks each of id's game files for implicit conversions that
# lose bits where an int is 16 bits, as under oocc. oocc itself doesn't warn of these (an int32_t assigned to an int is
# silent). The list goes to stdout; tools/audit16.py compares it with what has been reviewed.
#   audit16.sh SDKINCLUDE FILE...
set -u
inc=$1; shift
for f in "$@"; do
    # -funsigned-char: oocc's char. -D__fastcall__=: oocc's calling-convention keyword, in the SDK's headers.
    clang --target=msp430 -funsigned-char -fsyntax-only -std=gnu89 \
        -Wno-everything -Wconversion -Wno-sign-conversion -Wno-float-conversion -ferror-limit=0 \
        -nostdinc -isystem "$inc" -D__fastcall__= -D__OOCC__ -D__OODOS__ -DNORMALUNIX \
        -Idoom -Isrc/compat "$f" 2>&1
done
exit 0
