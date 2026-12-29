#ifndef ROLLMGR_SPREADSHEETREADER_H
#define ROLLMGR_SPREADSHEETREADER_H

#include "sheetdata.h"

#include <QList>

namespace SpreadsheetReader {

enum Format { Unknown, Xlsx, Xls, Csv, Html, XmlSpreadsheet };

// Detect the real format from the file contents (extensions are often wrong:
// many systems write CSV or HTML into a file called .xls).
Format detect(const QByteArray &head);
QString formatName(Format f);

bool read(const QString &path, const ReadOptions &opts, QList<SheetData> *sheets, QString *error,
          Format *detected = 0);

// File dialog filter for importable files.
QString fileFilter();

} // namespace SpreadsheetReader

#endif
