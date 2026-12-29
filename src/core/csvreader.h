#ifndef ROLLMGR_CSVREADER_H
#define ROLLMGR_CSVREADER_H

#include "sheetdata.h"

namespace CsvReader {

// Parse delimited text (comma, semicolon, tab or pipe; detected from the first line).
SheetData parse(const QString &text, QChar delimiter = QChar());
QChar detectDelimiter(const QString &text);

bool read(const QByteArray &bytes, const ReadOptions &opts, SheetData *out, QString *error);

} // namespace CsvReader

#endif
