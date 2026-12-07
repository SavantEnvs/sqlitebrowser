// Base64 encoder/decoder of src/extensions/extension-formats.c via its SQL functions toBase64() and
// unBase64(), as a round trip: the input (bound once as BLOB, once as TEXT) is encoded by toBase64(),
// the encoding is decoded again by unBase64(), and the decoded bytes must equal the input.
//
// unBase64() is NOT fed the raw input here. Its decoder indexes `unmap[]` with a plain (signed) char
// (`unmap[*(data++)]`, extension-formats.c:771), so every input holding a byte >= 0x80 reads before
// the array and halts UBSan. Fed raw bytes, that one bug is hit by roughly every tenth mutation and
// the target does nothing else (60 s of fork mode: 12,000 crashes, all at line 771, coverage flat), and
// Mayhem's run failed on it. The bug is recorded with its reproducer in
// mayhem/fuzz_base64/known-findings/; this harness fuzzes the rest of the encoder/decoder pair.
#include <sqlite3.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

extern "C" int sqlite3_extension_init(sqlite3 *db, char **pzErrMsg, const sqlite3_api_routines *pApi);

static sqlite3 *formats_db() {
  static sqlite3 *db = nullptr;
  if (!db) {
    sqlite3_auto_extension((void (*)(void))sqlite3_extension_init);
    if (sqlite3_open(":memory:", &db) != SQLITE_OK) __builtin_trap();
  }
  return db;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size > (1 << 20)) return -1;  // sqlite3_bind_* takes an int length; keep inputs bounded
  sqlite3 *db = formats_db();
  for (int mode = 0; mode < 2; mode++) {
    sqlite3_stmt *st = nullptr;
    if (sqlite3_prepare_v2(db, "SELECT toBase64(?1), unBase64(toBase64(?1))", -1, &st, nullptr) != SQLITE_OK) {
      sqlite3_finalize(st);  // older revisions may lack the functions
      return 0;
    }
    if (mode == 0) sqlite3_bind_blob(st, 1, data, (int)size, SQLITE_STATIC);
    else sqlite3_bind_text(st, 1, (const char *)data, (int)size, SQLITE_STATIC);
    if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_type(st, 1) != SQLITE_NULL) {
      const void *dec = sqlite3_column_blob(st, 1);
      int n = sqlite3_column_bytes(st, 1);
      // Round-trip oracle: unBase64(toBase64(x)) == x.
      if ((size_t)n != size || (n > 0 && memcmp(dec, data, size) != 0)) __builtin_trap();
    }
    sqlite3_finalize(st);
  }
  return 0;
}
