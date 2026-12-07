// DB4S's own SQL grammar (src/sql/parser, flex+bison) through the public object model:
// sqlb::Table/Index/View/Trigger::parseSQL, which DB4S runs on every sqlite_master row when a
// database is opened, then re-serialises the parsed object with sql() as the edit dialogs do.
#include <stddef.h>
#include <stdint.h>
#include <cctype>
#include <cstring>
#include <string>
#include "sql/sqlitetypes.h"

// DB4S picks the parseSQL overload from sqlite_master.type, which SQLite derives from the
// statement's leading keywords (CREATE [TEMP|TEMPORARY] [UNIQUE|VIRTUAL] TABLE/INDEX/VIEW/TRIGGER), so
// dispatch on those keywords the same way. (parseSQL dereferences the parse result unchecked when the
// statement is of another kind, which cannot happen for a schema row SQLite accepted.)
enum Kind { kNone, kTable, kIndex, kView, kTrigger };

static std::string next_word(const std::string &s, size_t &pos) {
  while (pos < s.size() && isspace(static_cast<unsigned char>(s[pos]))) pos++;
  size_t b = pos;
  while (pos < s.size() && isalpha(static_cast<unsigned char>(s[pos]))) pos++;
  std::string w = s.substr(b, pos - b);
  for (auto &c : w) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
  return w;
}

static Kind kind_of(const std::string &s) {
  size_t pos = 0;
  if (next_word(s, pos) != "CREATE") return kNone;
  std::string w = next_word(s, pos);
  if (w == "TEMP" || w == "TEMPORARY") w = next_word(s, pos);
  if (w == "UNIQUE") return next_word(s, pos) == "INDEX" ? kIndex : kNone;
  if (w == "VIRTUAL") return next_word(s, pos) == "TABLE" ? kTable : kNone;
  if (w == "TABLE") return kTable;
  if (w == "INDEX") return kIndex;
  if (w == "VIEW") return kView;
  if (w == "TRIGGER") return kTrigger;
  return kNone;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  // The schema SQL reaches parseSQL as SQLite TEXT read with sqlite3_column_text, i.e. a C string:
  // it ends at the first NUL, so do the same.
  std::string s(reinterpret_cast<const char *>(data), strnlen(reinterpret_cast<const char *>(data), size));
  switch (kind_of(s)) {
  case kTable:
    if (auto t = sqlb::Table::parseSQL(s)) {
      std::string out = t->sql();
      out += t->sql("temp", true);
      for (const auto &f : t->fields) out += f.toString();
      (void)t->rowidColumns();
    }
    break;
  case kIndex:
    if (auto i = sqlb::Index::parseSQL(s)) { std::string out = i->sql(); }
    break;
  case kView:
    if (auto v = sqlb::View::parseSQL(s)) { std::string out = v->sql(); }
    break;
  case kTrigger:
    if (auto tr = sqlb::Trigger::parseSQL(s)) { std::string out = tr->sql(); }
    break;
  default:
    return -1;
  }
  return 0;
}
