# Binary plist: trailer fields used without bounds checks

- **Where:** `src/extensions/extension-formats.c`, `readTrailer()` (lines 135-154) and `parsePlist()` line 625.
- **Cause:** the 32-byte bplist trailer is trusted as is. Nothing checks it against the buffer:
  - lines 135/137/139: the 4-byte object count, root reference and offset-table offset are built with
    `x = (x << 8) + byte` in a signed `int`; a top byte >= 0x80 overflows (UBSan: left shift not representable).
  - line 147: `malloc(objectCount * sizeof(long))` with an input-chosen count (libFuzzer: out-of-memory, malloc of ~17 GB).
  - line 154: the offset table is read at `buffer + offsetTableOffset`, for `objectCount * bytesPerOffset`
    bytes, without checking that this lies inside the buffer (ASan: heap-buffer-overflow / SEGV); `bytesPerOffset > 8`
    also overflows `n << 8` (line 154:15).
  - line 625: `cfg.offsetTable[cfg.rootObjectReference]` with a root reference >= object count (ASan: heap-buffer-overflow).
- **Reach:** `SELECT plist(x)`, `plistToJson(x)` or `plistDeserializedToJson(x)` on any value of 40+ bytes that
  starts with `bplist00`/`bplist01` (a DB4S display format applied to a cell, or a query).
- **Impact:** out-of-bounds heap reads of attacker-chosen distance, and attacker-sized allocations.
- **Fix:** read the trailer's 8-byte fields as unsigned 64-bit values, and reject the plist unless
  `1 <= bytesPerOffset,bytesPerReference <= 8`, `rootObjectReference < objectCount`, and
  `offsetTableOffset + objectCount * bytesPerOffset <= bufferLength - 32`; check every offset read from the
  table (and every object's length) against `bufferLength - 32` the same way.
- **Reproducers:** `trailer-offset-oob.bplist` (offset table at 0x10000 in a 40-byte input; line 154) and
  `root-ref-oob.bplist` (root reference 0x1000, one object; line 625).
  `SELECT plist(readfile('trailer-offset-oob.bplist'))`.

This one root cause is most of what `fuzz_plist` finds: of 400 crashing inputs sampled from a 90 s local
fork run, about 70% stop in `readTrailer()` and another 12% at line 625, before the object parser runs. A
mutation that touches the last 32 bytes, or shortens the input so they move, almost always hits it. The
harness still passes raw bytes: DB4S hands these functions whatever a cell holds, so there is no contract to
check before the call, and the seeds (whole, valid bplists) keep the object parser reachable.
