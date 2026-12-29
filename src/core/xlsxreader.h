#ifndef ROLLMGR_XLSXREADER_H
#define ROLLMGR_XLSXREADER_H

#include "sheetdata.h"

#include <QList>

namespace XlsxReader {

// Read every worksheet of an Office Open XML workbook (.xlsx / .xlsm).
bool read(const QString &path, QList<SheetData> *sheets, QString *error);

} // namespace XlsxReader

#endif
