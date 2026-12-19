# S3: reading the WAD

How the port reads `DOOM.WAD` on the OO-2: from a volume of its own, into blocks of memory, checked against the
host.

| File | What it is |
| --- | --- |
| `s3test.c` | the OO-2 program: opens the WAD, reads its directory and lumps, times them, prints CRC-32s |
| `mktest.py` | writes `s3.test` from the WAD on the host, with what the program should print |

## How it reads

- **The volume:** `DOOM.WAD` (11,159,840 bytes) goes on `WAD.OOF`, a 16 MB OOFS volume of its own. It's put on the
  card's FAT side with `oo2-mkcard --file` and mounted read-only at boot as `WAD:`. The SDK's `SYSTEM:` has no room
  for it.
- **The directory:** 2,194 entries of 16 bytes, 35 KB, read into one `malloc` block.
- **A lump** goes into a `mem_alloc` block of whole pages. A lump over 64 KB gets one block across banks (`MAF_CROSS`).
  - It is read in pieces of at most 32 KB that never cross a bank: `FS_READ` refuses a buffer that does.
  - C reaches a byte past a bank by its address as an `unsigned long`, not by pointer arithmetic, which wraps within
    a bank (the Programmer's Guide, chapter 8).

## The check

`mktest.py` reads the same WAD on the host. `s3.test` then waits for:
- the lump count;
- E1M1's ten lumps' byte total;
- the CRC-32 of `PLAYPAL`, E1M1's `SIDEDEFS` and `TITLEPIC`. `TITLEPIC`, at 68,168 bytes, is read across a bank.

The script carries figures from the WAD, so it is made into `build/` and never committed. **A missing WAD is an
error, never a skip.**

**Seen to fail** (each alone):
- no WAD on the host, in `mktest.py`;
- no volume on the card;
- one byte of `TITLEPIC` changed, in its second bank: a different CRC;
- reads allowed to cross a bank: `FS_READ` refuses `TITLEPIC`'s.
- `PLAYPAL`'s size in the directory set past the file's end: the program refuses the lump.

The program also refuses a header whose directory it can't hold (over 4,000 lumps, or outside the file), and an
E1M1 without ten lumps after it.

## Result (2026-12-18, SDK 0.2.0, in the emulator at 10.23 MHz)

`s3.test` passes: 2,194 lumps, E1M1's 55,714 bytes, and the three CRCs, as the host has them.

| What | Time |
| --- | --- |
| Opening `WAD:/DOOM.WAD` | 13 ms |
| The directory, 35 KB | 22 ms |
| 1 MB read in sequence, 32 KB a read | 568 ms: **about 1.8 MB/s** |
| E1M1's ten lumps, 55,714 bytes, a seek and a block each | 79 ms |

So loading a level's data is quick. At 1.8 MB/s, the whole WAD would take about 6 s to read, so D2 should load per
level, as DOOM's zone does, and never the whole WAD.

## Run it

The WAD must be at `private/DOOM.WAD` ([docs/BUILD.md](../../docs/BUILD.md#the-wad)). In a worktree, `private` is one
symlink to the main checkout's.

```sh
cd spikes/s3
mkdir -p build
python3 -I mktest.py ../../private/DOOM.WAD build/s3.test
rm -f build/WAD.OOF
$OO2SDK/bin/mkfs.oofs -s 16M -L WAD -q build/WAD.OOF
$OO2SDK/bin/oofs build/WAD.OOF cp ../../private/DOOM.WAD :DOOM.WAD
$OO2SDK/bin/cl65 -t oodos -O -Oi -o build/S3TEST.816 s3test.c os.lib
$OO2SDK/bin/oo2-mkcard --command S3TEST=build/S3TEST.816 --file WAD.OOF=build/WAD.OOF \
    --run 'MOUNT WAD: WAD.OOF -RO' build/s3.img
$OO2SDK/bin/oo2-test --timeout 600 --transcript build/t.log build/s3.img build/s3.test
```

The card carries the WAD: it is private, never uploaded or shared.
