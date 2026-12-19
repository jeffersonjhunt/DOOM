"""ast16: what clang's -Wconversion doesn't report, found in its syntax tree (clang -Xclang -ast-dump=json).

    clang ... -Xclang -ast-dump=json FILE | python3 ast16.py

Run by audit16.sh inside the audit16 image, where clang has oocc's widths. Each finding is printed as a clang
warning, "FILE:LINE:COL: warning: ast16: ...", for tools/audit16.py to compare with tools/audit16/reviewed.txt. Three
kinds, each a value that loses bits where an int is 16 bits and not on the host:
  - arithmetic (* << + -) done in a 16-bit int and only then widened to 32 bits (cmd->forwardmove*2048 passed as a
    fixed_t), unless every operand is a constant (clang's -Winteger-overflow covers those);
  - an explicit cast of a 32-bit value to int or unsigned ((unsigned)rw_scale);
  - an int OP= a 32-bit value (free += block->size), which -Wconversion doesn't report.
Only code in doom/ is reported. A macro is reported where it is used.
"""
import json
import sys

OPS = ("*", "<<", "+", "-")
INT16 = ("int", "unsigned int")


def qt(t):
    t = t or {}
    return t.get("desugaredQualType") or t.get("qualType", "")


class Where:
    """clang's JSON omits a location's file and line when they equal the last ones it wrote, in the order it wrote
    them, so every location is read in that order. A location in a macro has a spelling and an expansion; the
    expansion is where the code is used."""

    def __init__(self):
        self.f, self.l, self.c = "", 0, 0

    def read(self, loc):
        if not loc:
            return None
        if "spellingLoc" in loc or "expansionLoc" in loc:
            self.read(loc.get("spellingLoc"))
            return self.read(loc.get("expansionLoc"))
        if "file" in loc:
            self.f = loc["file"]
        if "line" in loc:
            self.l = loc["line"]
        if "col" in loc:
            self.c = loc["col"]
        return (self.f, self.l, self.c)


def strip(n):
    while n.get("kind") == "ParenExpr" or (n.get("kind") == "ImplicitCastExpr" and qt(n.get("type")) in INT16):
        n = (n.get("inner") or [{}])[0]
    return n


def allconst(n):
    k = n.get("kind")
    if k in ("IntegerLiteral", "CharacterLiteral", "UnaryExprOrTypeTraitExpr"):
        return True
    if k == "DeclRefExpr":
        return (n.get("referencedDecl") or {}).get("kind") == "EnumConstantDecl"
    ch = n.get("inner") or []
    return bool(ch) and k not in ("CallExpr", "MemberExpr", "ArraySubscriptExpr") and all(allconst(c) for c in ch)


def walk(n, w, out):
    at = w.read(n.get("loc"))
    rng = n.get("range") or {}
    begin = w.read(rng.get("begin"))
    w.read(rng.get("end"))
    at = begin or at
    k = n.get("kind")
    if at and at[0].startswith("doom/"):
        if k == "ImplicitCastExpr" and n.get("castKind") == "IntegralCast" and "long" in qt(n.get("type")):
            inner = strip((n.get("inner") or [{}])[0])
            if inner.get("kind") == "BinaryOperator" and inner.get("opcode") in OPS \
                    and qt(inner.get("type")) in INT16 and not allconst(inner):
                out.append((at, "ast16: '%s' done in 16-bit '%s', then widened to '%s'"
                            % (inner["opcode"], qt(inner.get("type")), qt(n.get("type")))))
        elif k == "CStyleCastExpr" and qt(n.get("type")) in INT16:
            src = qt(((n.get("inner") or [{}])[0]).get("type"))
            if "long" in src:
                out.append((at, "ast16: explicit cast of '%s' to 16-bit '%s'" % (src, qt(n.get("type")))))
        elif k == "CompoundAssignOperator" and "long" in qt(n.get("computeResultType")) \
                and "long" not in qt(n.get("type")):
            out.append((at, "ast16: '%s' into 16-bit '%s' of a '%s'"
                        % (n.get("opcode"), qt(n.get("type")), qt(n.get("computeResultType")))))
    for c in n.get("inner") or []:
        walk(c, w, out)


def main():
    sys.setrecursionlimit(100000)
    tree = json.load(sys.stdin)
    out = []
    walk(tree, Where(), out)
    for (f, l, c), msg in out:
        print("%s:%d:%d: warning: %s" % (f, l, c, msg))
    print("ast16: checked", file=sys.stderr)


if __name__ == "__main__":
    main()
