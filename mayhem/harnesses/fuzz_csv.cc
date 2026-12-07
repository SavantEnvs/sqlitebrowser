// CSVParser (src/csvparser.cpp), the parser behind --import-csv and the Import CSV dialog.
// The first three bytes choose trimming, the field separator and the quote character (the
// dialog's options); the rest is the CSV text read through a QTextStream as DB4S does.
#include <stddef.h>
#include <stdint.h>
#include <QByteArray>
#include <QTextStream>
#include "csvparser.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 3) return -1;
  static const char32_t seps[] = {',', ';', '\t', '|', ' ', 0x00A7 /* § */, 0x20AC /* € */, ':'};
  static const char32_t quotes[] = {'"', '\'', 0, '#', 0x00B4 /* ´ */, '`'};
  bool trim = data[0] & 1;
  char32_t sep = seps[data[1] % (sizeof(seps) / sizeof(seps[0]))];
  char32_t quote = quotes[data[2] % (sizeof(quotes) / sizeof(quotes[0]))];
  QByteArray bytes(reinterpret_cast<const char *>(data + 3), static_cast<int>(size - 3));
  QTextStream stream(&bytes, QIODevice::ReadOnly);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
  stream.setCodec("UTF-8");  // fixed codec: the result must not depend on the locale
#endif
  CSVParser parser(trim, sep, quote);
  size_t total = 0;
  parser.parse([&total](size_t, const CSVRow &row) -> bool {
    for (size_t i = 0; i < row.num_fields; i++) {
      const CSVField &f = row.fields[i];
      for (uint64_t k = 0; k < f.data_length; k++) total += static_cast<unsigned char>(f.data[k]);
    }
    return true;
  }, stream);
  return 0;
}
