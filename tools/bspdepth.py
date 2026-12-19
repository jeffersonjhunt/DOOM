"""bspdepth: each map's deepest BSP tree, the most R_RenderBSPNode can recurse.

    python3 -I tools/bspdepth.py WAD

For each map (ExMy or MAPxx), the depth of its NODES tree: the nodes on the longest path from the root to a
subsector, so the most R_RenderBSPNode calls a frame can have on the stack at once (one a node, and one for the
subsector at the end). Prints a line a map and, last, the deepest: "deepest ExMy N". Reads the WAD only; prints
counts, nothing of the WAD's own data. Exit 1 if it finds no map."""
import re
import struct
import sys

NF_SUBSECTOR = 0x8000


def depth(nodes, n):
    """Calls on the stack for node n: itself, and the deeper of its two children's (iteratively, no recursion)."""
    best = 0
    stack = [(n, 1)]
    while stack:
        n, d = stack.pop()
        if n & NF_SUBSECTOR:
            best = max(best, d)
            continue
        if n >= len(nodes):
            raise ValueError("node %d past the %d nodes" % (n, len(nodes)))
        for child in nodes[n]:
            stack.append((child, d + 1))
    return best


def main(argv):
    if len(argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    d = open(argv[1], "rb").read()
    n, o = struct.unpack_from("<ii", d, 4)
    lumps = [struct.unpack_from("<ii8s", d, o + 16 * i) for i in range(n)]
    maps = []
    for i, (pos, size, name) in enumerate(lumps):
        name = name.rstrip(b"\0").decode("latin-1")
        if not re.fullmatch(r"E\dM\d|MAP\d\d", name):
            continue
        for p, s, nm in lumps[i + 1:i + 11]:
            if nm.rstrip(b"\0") == b"NODES":
                count = s // 28
                nodes = [struct.unpack_from("<HH", d, p + 28 * k + 24) for k in range(count)]
                # one subsector and no nodes: R_RenderBSPNode (-1) goes straight to it
                dep = depth(nodes, count - 1) if count else 1
                maps.append((name, count, dep))
                print("%s %d nodes, depth %d" % (name, count, dep))
                break
    if not maps:
        print("bspdepth: no maps in %s" % argv[1], file=sys.stderr)
        return 1
    m = max(maps, key=lambda x: x[2])
    print("deepest %s %d" % (m[0], m[2]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
