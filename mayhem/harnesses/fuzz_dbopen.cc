// A SQLite database file opened in DB Browser for SQLite and browsed, as `sqlitebrowser <db> -t <table>`
// does: DBBrowserDB::open (schema load, sqlite_master -> sqlb::*::parseSQL, pragmas) and then a
// SqliteTableModel per table/view (Query building incl. WITHOUT ROWID / multi-column primary keys,
// RowLoader thread, RowCache), reading the cells of the first rows.
//
// Kept across inputs on purpose: the QApplication (Qt allows one per process) and the DBBrowserDB
// object, which DB4S reuses the same way when the user opens another file; open() resets its
// per-file state and close() drops the connection and the schema after every input.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include <QApplication>
#include <QString>

#include "db4s_browse.h"

static QApplication *g_app;
static DBBrowserDB *g_db;
static std::string g_tmpdir;

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv) {
  const char *tmp = getenv("TMPDIR");
  g_tmpdir = (tmp && *tmp) ? tmp : "/tmp";
  // Headless Qt, and a private settings location (DB4S reads its QSettings from $HOME).
  setenv("QT_QPA_PLATFORM", "offscreen", 1);
  std::string home = g_tmpdir + "/db4s-fuzz-home";
  mkdir(home.c_str(), 0700);
  setenv("HOME", home.c_str(), 1);
  setenv("XDG_CONFIG_HOME", home.c_str(), 1);
  setenv("XDG_RUNTIME_DIR", home.c_str(), 1);
  g_app = new QApplication(*argc, *argv);
  g_db = new DBBrowserDB();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string path = g_tmpdir + "/db4s-fuzz-XXXXXX";
  int fd = mkstemp(&path[0]);
  if (fd < 0) return 0;
  size_t off = 0;
  while (off < size) {
    ssize_t n = write(fd, data + off, size - off);
    if (n <= 0) break;
    off += static_cast<size_t>(n);
  }
  close(fd);

  if (g_db->open(QString::fromStdString(path), /*readOnly=*/true)) {
    browse_all(*g_db);
    g_db->close();
  }
  unlink(path.c_str());
  return 0;
}
