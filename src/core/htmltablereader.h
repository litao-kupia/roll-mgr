#ifndef ROLLMGR_HTMLTABLEREADER_H
#define ROLLMGR_HTMLTABLEREADER_H

#include "sheetdata.h"

#include <QList>

// Many systems "export to Excel" by writing an HTML table into a file named .xls.
namespace HtmlTableReader {

bool looksLikeHtml(const QByteArray &head);
bool read(const QByteArray &bytes, const ReadOptions &opts, QList<SheetData> *sheets, QString *error);

} // namespace HtmlTableReader

#endif
