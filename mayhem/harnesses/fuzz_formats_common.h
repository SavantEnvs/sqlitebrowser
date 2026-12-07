// Shared setup for the extension-formats.c harnesses: register the extension the way
// SQLite loads it (sqlite3_auto_extension -> sqlite3_extension_init with the real API table),
// then call the SQL functions through a prepared statement, exactly as DB4S does when a
// cell is shown through a "display format" (SELECT plistToJson(col) ...).
#include <sqlite3.h>
#include <stddef.h>
#include <stdint.h>

extern "C" int sqlite3_extension_init(sqlite3 *db, char **pzErrMsg, const sqlite3_api_routines *pApi);

static sqlite3 *formats_db() {
  static sqlite3 *db = nullptr;
  if (!db) {
    sqlite3_auto_extension((void (*)(void))sqlite3_extension_init);
    if (sqlite3_open(":memory:", &db) != SQLITE_OK) __builtin_trap();
  }
  return db;
}

// Runs `sql` once with ?1 bound to the input as BLOB, and once as TEXT. Every result column is read
// (forcing the function to run and its result to be materialised). A missing function (older
// revisions lack plistToJson) only makes prepare fail, which is skipped.
static void run_formats(const char *sql, const uint8_t *data, size_t size) {
  sqlite3 *db = formats_db();
  for (int mode = 0; mode < 2; mode++) {
    sqlite3_stmt *st = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &st, nullptr) != SQLITE_OK) { sqlite3_finalize(st); continue; }
    if (mode == 0) sqlite3_bind_blob(st, 1, data, (int)size, SQLITE_STATIC);
    else sqlite3_bind_text(st, 1, (const char *)data, (int)size, SQLITE_STATIC);
    while (sqlite3_step(st) == SQLITE_ROW) {
      for (int i = 0; i < sqlite3_column_count(st); i++) {
        const unsigned char *t = sqlite3_column_text(st, i);
        int n = sqlite3_column_bytes(st, i);
        volatile unsigned sum = 0;
        for (int k = 0; t && k < n; k++) sum += t[k];
      }
    }
    sqlite3_finalize(st);
  }
}
