// Browse every table/view of the open database the way the Browse Data tab does: a SqliteTableModel per
// object (Query building incl. WITHOUT ROWID / multi-column primary keys, RowLoader thread, RowCache),
// reading the cells of the first rows.
#include <algorithm>
#include <utility>
#include <vector>
#include "sqlitedb.h"
#include "sqlitetablemodel.h"
#include "sql/Query.h"

static void browse_all(DBBrowserDB &db) {
  std::vector<std::pair<sqlb::ObjectIdentifier, bool>> objects;
  for (const auto &schema : db.schemata)
    for (const auto &obj : schema.second.tables)
      if (obj.second && objects.size() < 16)
        objects.emplace_back(sqlb::ObjectIdentifier(schema.first, obj.first), obj.second->isView());
  for (const auto &o : objects) {
    SqliteTableModel model(db, nullptr, QString(), /*force_wait=*/true);
    model.setQuery(sqlb::Query(o.first, o.second));
    model.waitUntilIdle();
    int rows = std::min(model.rowCount(), 64);
    int cols = model.columnCount();
    for (int r = 0; r < rows; r++)
      for (int c = 0; c < cols; c++) {
        (void)model.data(model.index(r, c), Qt::DisplayRole);
        (void)model.data(model.index(r, c), Qt::EditRole);
      }
    model.waitUntilIdle();
  }
}
