# fuzz_plist: known upstream bugs

Root causes behind the defects of [fuzz-plist #2](https://app.mayhem.security/savantenvs/sqlitebrowser/fuzz-plist/2),
grouped by first project frame in `src/extensions/extension-formats.c`. All are real bugs in DB4S's
binary-plist display formats, reached through the SQL functions the way DB4S calls them.

| Root cause | First frame(s) | Record |
|---|---|---|
| Trailer fields not checked against the buffer | `readTrailer` 135/137/139/147/154, `parsePlist` 625 | `bplist-unchecked-trailer/` |
| No cycle/depth check when following references | `createObject` 186 (via `readArray`/`readDictionary`) | `bplist-reference-cycle/` |
| `offset = (offset << 8) \| byte` in a signed `long` overflows when `bytesPerReference > 8` | `readDictionary` 262 (and `readArray` 239) | fix: reject reference sizes above 8 (same check as the trailer fix) |
| `sprintf(text, "%f", obj->data.real)` into `char text[32]`; a large double prints 300+ characters | `displayObject` 473 (stack-buffer-overflow) | fix: `snprintf(text, sizeof text, "%g", ...)` |
| Dictionary key that is not a string is read as `data.text` and passed to `strlen` | `isJsonString` 1001 from `displayObjectAsJson` 1178 | fix: check that the key type is 0x05 or 0x06 first |
