#include "spreadsheetml.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QXmlStreamReader>

namespace SpreadsheetMl {

bool looksLikeSpreadsheetMl(const QByteArray &head)
{
    const QByteArray h = head.left(4096);
    return h.contains("urn:schemas-microsoft-com:office:spreadsheet") && h.contains("<Workbook");
}

static QString attr(const QXmlStreamReader &xml, const char *localName)
{
    const QXmlStreamAttributes attrs = xml.attributes();
    for (int i = 0; i < attrs.size(); ++i)
        if (attrs.at(i).name() == QLatin1String(localName))
            return attrs.at(i).value().toString();
    return QString();
}

bool read(const QByteArray &bytes, QList<SheetData> *sheets, QString *error)
{
    sheets->clear();
    QXmlStreamReader xml(bytes);
    SheetData *sheet = 0;
    int row = -1;
    int col = -1;
    while (!xml.atEnd()) {
        const QXmlStreamReader::TokenType tt = xml.readNext();
        if (tt == QXmlStreamReader::StartElement) {
            const QStringRef name = xml.name();
            if (name == QLatin1String("Worksheet")) {
                sheets->append(SheetData());
                sheet = &(*sheets)[sheets->size() - 1];
                sheet->name = attr(xml, "Name");
                row = -1;
            } else if (sheet && name == QLatin1String("Row")) {
                const QString idx = attr(xml, "Index");
                row = idx.isEmpty() ? row + 1 : idx.toInt() - 1;
                col = -1;
            } else if (sheet && name == QLatin1String("Cell")) {
                const QString idx = attr(xml, "Index");
                col = idx.isEmpty() ? col + 1 : idx.toInt() - 1;
                const QString across = attr(xml, "MergeAcross");
                // read <Data>
                QVariant value;
                while (!xml.atEnd()) {
                    const QXmlStreamReader::TokenType ct = xml.readNext();
                    if (ct == QXmlStreamReader::EndElement && xml.name() == QLatin1String("Cell"))
                        break;
                    if (ct == QXmlStreamReader::StartElement && xml.name() == QLatin1String("Data")) {
                        const QString type = attr(xml, "Type");
                        const QString text = xml.readElementText(QXmlStreamReader::IncludeChildElements);
                        if (type == QLatin1String("Number")) {
                            bool ok = false;
                            const double d = text.toDouble(&ok);
                            value = ok ? QVariant(d) : QVariant(text);
                        } else if (type == QLatin1String("DateTime")) {
                            const QDateTime dt = QDateTime::fromString(text.left(19), Qt::ISODate);
                            value = dt.isValid() ? QVariant(dt) : QVariant(text);
                        } else if (type == QLatin1String("Boolean")) {
                            value = (text.trimmed() == QLatin1String("1"));
                        } else {
                            value = text;
                        }
                    }
                }
                if (value.isValid() && row >= 0 && col >= 0)
                    sheet->setCell(row, col, value);
                if (!across.isEmpty())
                    col += across.toInt();
            }
        }
    }
    if (xml.hasError() && sheets->isEmpty()) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "The XML spreadsheet could not be read: %1")
                             .arg(xml.errorString());
        return false;
    }
    for (int i = 0; i < sheets->size(); ++i)
        (*sheets)[i].trim();
    if (sheets->isEmpty()) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "The workbook contains no worksheets.");
        return false;
    }
    return true;
}

} // namespace SpreadsheetMl
