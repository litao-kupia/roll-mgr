#include "spreadsheetreader.h"
#include "csvreader.h"
#include "htmltablereader.h"
#include "spreadsheetml.h"
#include "xlsreader.h"
#include "xlsxreader.h"

#include <QCoreApplication>
#include <QFile>

namespace SpreadsheetReader {

Format detect(const QByteArray &head)
{
    if (head.startsWith("PK\x03\x04"))
        return Xlsx;
    if (head.startsWith("\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1"))
        return Xls;
    QByteArray h = head;
    if (h.startsWith("\xEF\xBB\xBF"))
        h.remove(0, 3);
    if (SpreadsheetMl::looksLikeSpreadsheetMl(h))
        return XmlSpreadsheet;
    if (HtmlTableReader::looksLikeHtml(h))
        return Html;
    return Csv;
}

QString formatName(Format f)
{
    switch (f) {
    case Xlsx:
        return QStringLiteral("Excel (.xlsx)");
    case Xls:
        return QStringLiteral("Excel 97-2003 (.xls)");
    case Csv:
        return QStringLiteral("CSV / text");
    case Html:
        return QStringLiteral("HTML table");
    case XmlSpreadsheet:
        return QStringLiteral("XML Spreadsheet 2003");
    default:
        return QString();
    }
}

bool read(const QString &path, const ReadOptions &opts, QList<SheetData> *sheets, QString *error, Format *detected)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "Cannot open file: %1").arg(f.errorString());
        return false;
    }
    const QByteArray head = f.peek(8192);
    const Format fmt = detect(head);
    if (detected)
        *detected = fmt;
    switch (fmt) {
    case Xlsx:
        f.close();
        return XlsxReader::read(path, sheets, error);
    case Xls:
        return XlsReader::read(f.readAll(), sheets, error);
    case XmlSpreadsheet:
        return SpreadsheetMl::read(f.readAll(), sheets, error);
    case Html:
        return HtmlTableReader::read(f.readAll(), opts, sheets, error);
    case Csv:
    default: {
        SheetData s;
        if (!CsvReader::read(f.readAll(), opts, &s, error))
            return false;
        sheets->clear();
        sheets->append(s);
        return true;
    }
    }
}

QString fileFilter()
{
    return QCoreApplication::translate("SpreadsheetReader", "Spreadsheets (*.xlsx *.xlsm *.xls *.csv *.txt *.tsv)")
            + QStringLiteral(";;")
            + QCoreApplication::translate("SpreadsheetReader", "Excel workbooks (*.xlsx *.xlsm *.xls)")
            + QStringLiteral(";;")
            + QCoreApplication::translate("SpreadsheetReader", "CSV files (*.csv *.txt *.tsv)")
            + QStringLiteral(";;")
            + QCoreApplication::translate("SpreadsheetReader", "All files (*)");
}

} // namespace SpreadsheetReader
