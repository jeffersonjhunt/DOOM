"""S4 (#71): the OO-AP's vector memory for every map of the WAD, in ooap-requests.md's M7 layout.

    python3 -I spikes/s4/vecmem.py private/DOOM.WAD

Each table is a run of 8-byte slots (ooap.h's OOAP_SLOT), its records packed as the record's size allows, as
sightmodel.c lays them out: nodes 16 bytes, subsectors 4, segs 4, lines 32, sectors 8; then the WAD's BLOCKMAP as it
is. REJECT and the things stay on the CPU and aren't counted. Prints one row a map, its sizes in bytes and KB (1,024
bytes), against the card's 256 KB; then the median map, and the largest. The records' counts come from the lumps' lengths: a mapnode_t is
28 bytes, a mapsubsector_t 4, a mapseg_t 12, a maplinedef_t 14, a mapsector_t 26 (doom/doomdata.h).
"""

import struct
import sys

SLOT = 8
VMEM = 256 * 1024
RAW = {"NODES": 28, "SSECTORS": 4, "SEGS": 12, "LINEDEFS": 14, "SECTORS": 26}
PACKED = {"NODES": 16, "SSECTORS": 4, "SEGS": 4, "LINEDEFS": 32, "SECTORS": 8}
SIGHT = ["NODES", "SSECTORS", "SEGS", "LINEDEFS", "SECTORS"]
MAPLUMPS = ["THINGS", "LINEDEFS", "SIDEDEFS", "VERTEXES", "SEGS", "SSECTORS", "NODES", "SECTORS", "REJECT",
            "BLOCKMAP"]


def slots(n):
    return (n + SLOT - 1) // SLOT * SLOT


def directory(path):
    with open(path, "rb") as f:
        kind, n, at = struct.unpack("<4sii", f.read(12))
        if kind not in (b"IWAD", b"PWAD"):
            raise SystemExit(f"vecmem: {path} is not a WAD")
        f.seek(at)
        d = f.read(16 * n)
    return [(struct.unpack_from("<ii", d, 16 * i), d[16 * i + 8:16 * i + 16].rstrip(b"\0").decode("ascii"))
            for i in range(n)]


def main(argv):
    if len(argv) != 1:
        raise SystemExit(__doc__)
    lumps = directory(argv[0])
    rows = []
    for i, ((_, _), name) in enumerate(lumps):
        if not (len(name) == 4 and name[0] == "E" and name[2] == "M"):
            continue
        sizes = {}
        for k, want in enumerate(MAPLUMPS):
            (_, length), got = lumps[i + 1 + k]
            if got != want:
                raise SystemExit(f"vecmem: {name}'s lump {k + 1} is {got}, not {want}")
            sizes[want] = length
        counts = {t: sizes[t] // RAW[t] for t in RAW}
        sight = sum(slots(counts[t] * PACKED[t]) for t in SIGHT)
        allb = sight + slots(sizes["BLOCKMAP"])
        raw = sum(sizes.values())
        rows.append((name, counts, sizes["BLOCKMAP"], sight, allb, raw))
    if len(rows) == 0:
        raise SystemExit("vecmem: no ExMy maps")
    print("| Map | Nodes | Subsectors | Segs | Lines | Sectors | Blockmap | Sight's tables | All | Left of 256 KB |"
          " The map's lumps, raw |")
    print("| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |")
    for name, c, bm, sight, allb, raw in rows:
        print(f"| {name} | {c['NODES']:,} | {c['SSECTORS']:,} | {c['SEGS']:,} | {c['LINEDEFS']:,} | {c['SECTORS']:,}"
              f" | {bm:,} B | {sight / 1024:.1f} KB | {allb / 1024:.1f} KB | {(VMEM - allb) / 1024:.1f} KB"
              f" | {raw / 1024:.1f} KB |")
    sizes = sorted(r[4] for r in rows)
    print(f"vecmem: the median map {sizes[len(sizes) // 2] / 1024:.1f} KB;"
          f" {sum(1 for b in sizes if b < 56 * 1024)} of {len(sizes)} under 56 KB")
    big = max(rows, key=lambda r: r[4])
    print(f"vecmem: {len(rows)} maps; the largest, {big[0]}, {big[4]:,} B ({big[4] / 1024:.1f} KB) of {VMEM:,}")
    over = [r[0] for r in rows if r[4] > VMEM]
    if over:
        print("vecmem: over the 256 KB: " + ", ".join(over))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
