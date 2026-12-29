#ifndef ROLLMGR_SPREADSHEETML_H
#define ROLLMGR_SPREADSHEETML_H

#include "sheetdata.h"

#include <QList>

// "XML Spreadsheet 2003" files, another common disguise for .xls exports.
namespace SpreadsheetMl {

bool looksLikeSpreadsheetMl(const QByteArray &head);
bool read(const QByteArray &bytes, QList<SheetData> *sheets, QString *error);

} // namespace SpreadsheetMl

#endif
