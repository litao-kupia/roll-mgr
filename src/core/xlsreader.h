#ifndef ROLLMGR_XLSREADER_H
#define ROLLMGR_XLSREADER_H

#include "sheetdata.h"

#include <QList>

namespace XlsReader {

// Read every worksheet of a binary Excel 97-2003 workbook (BIFF8 inside an OLE2 compound file).
bool read(const QByteArray &fileData, QList<SheetData> *sheets, QString *error);

} // namespace XlsReader

#endif
