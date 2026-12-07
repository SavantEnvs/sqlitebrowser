# unBase64(): out-of-bounds read of `unmap[]` on bytes >= 0x80

- **Where:** `src/extensions/extension-formats.c:771`, `decodeBase64()`: `d = unmap[*(data++)];`
- **Cause:** `data` is `const char *`, which is signed on x86-64, so a byte >= 0x80 becomes a negative
  index (-1..-128) into the 256-entry `unmap[]` table and reads the memory before it.
- **Reach:** `SELECT unBase64(x)` on any TEXT or BLOB value holding such a byte (a DB4S display format
  applied to a cell, or a query). UBSan: `index -61 out of bounds for type 'unsigned char[256]'`.
- **Impact:** an out-of-bounds read of up to 128 bytes before a global array; the value read decides
  whether the byte is treated as a valid character, so the decoded output is wrong.
- **Fix (one line):** index with an unsigned byte: `d = unmap[(unsigned char)*(data++)];`
- **Reproducer:** `crash.txt` (`printf 'AAE\303AwQFBCAwQFBg'`); `SELECT unBase64(readfile('crash.txt'))`.

This bug is why `fuzz_base64` checks a round trip, `unBase64(toBase64(x)) == x`, and does not feed
raw bytes to `unBase64()`: raw bytes hit this line on about every tenth mutation, and nothing else gets fuzzed.
