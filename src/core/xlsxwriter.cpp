#include "xlsxwriter.h"
#include "excelutil.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QSaveFile>

#include <private/qzipwriter_p.h>

namespace {

QString xmlEscape(const QString &s)
{
    QString out;
    out.reserve(s.size() + 8);
    for (int i = 0; i < s.size(); ++i) {
        const QChar c = s.at(i);
        const ushort u = c.unicode();
        if (u == '&')
            out += QLatin1String("&amp;");
        else if (u == '<')
            out += QLatin1String("&lt;");
        else if (u == '>')
            out += QLatin1String("&gt;");
        else if (u == '"')
            out += QLatin1String("&quot;");
        else if (u < 0x20 && u != 0x09 && u != 0x0A && u != 0x0D)
            continue; // not allowed in XML 1.0
        else if (u == 0xFFFE || u == 0xFFFF)
            continue;
        else
            out += c;
    }
    return out;
}

QString cellRef(int row, int col)
{
    return ExcelUtil::columnName(col) + QString::number(row + 1);
}

const char *kStyles =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<numFmts count=\"3\">"
        "<numFmt numFmtId=\"164\" formatCode=\"yyyy\\-mm\\-dd\\ hh:mm:ss\"/>"
        "<numFmt numFmtId=\"165\" formatCode=\"0.0%\"/>"
        "<numFmt numFmtId=\"166\" formatCode=\"yyyy\\-mm\\-dd\"/>"
        "</numFmts>"
        "<fonts count=\"5\">"
        "<font><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "<font><b/><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "<font><b/><sz val=\"14\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "<font><i/><sz val=\"10\"/><color rgb=\"FF808080\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "<font><sz val=\"11\"/><color rgb=\"FF808080\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "</fonts>"
        "<fills count=\"8\">"
        "<fill><patternFill patternType=\"none\"/></fill>"
        "<fill><patternFill patternType=\"gray125\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFDDE5F0\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFE2F0D9\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFFFEBC2\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFF8D0D0\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFF2F2F2\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFE8DDF2\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "</fills>"
        "<borders count=\"2\">"
        "<border><left/><right/><top/><bottom/><diagonal/></border>"
        "<border><left style=\"thin\"><color rgb=\"FFBFBFBF\"/></left><right style=\"thin\"><color rgb=\"FFBFBFBF\"/></right>"
        "<top style=\"thin\"><color rgb=\"FFBFBFBF\"/></top><bottom style=\"thin\"><color rgb=\"FFBFBFBF\"/></bottom><diagonal/></border>"
        "</borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"15\">"
        // 0 Default
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
        // 1 Header
        "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\">"
        "<alignment horizontal=\"center\" vertical=\"center\" wrapText=\"1\"/></xf>"
        // 2 Title
        "<xf numFmtId=\"0\" fontId=\"2\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyFont=\"1\"/>"
        // 3 Normal
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"3\" borderId=\"1\" xfId=\"0\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>"
        // 4 Late
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"4\" borderId=\"1\" xfId=\"0\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>"
        // 5 Absent
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"5\" borderId=\"1\" xfId=\"0\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>"
        // 6 Off
        "<xf numFmtId=\"0\" fontId=\"4\" fillId=\"6\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>"
        // 7 Cell
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyBorder=\"1\"/>"
        // 8 DateTime
        "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyBorder=\"1\"/>"
        // 9 Percent
        "<xf numFmtId=\"165\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyBorder=\"1\"/>"
        // 10 Bold
        "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyBorder=\"1\"/>"
        // 11 Date
        "<xf numFmtId=\"166\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyBorder=\"1\"/>"
        // 12 Muted
        "<xf numFmtId=\"0\" fontId=\"3\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyFont=\"1\"/>"
        // 13 Number
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>"
        // 14 Excused
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"7\" borderId=\"1\" xfId=\"0\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>"
        "</cellXfs>"
        "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"
        "</styleSheet>";

} // namespace

XlsxWriter::XlsxWriter() {}

QString XlsxWriter::sanitizeSheetName(const QString &name)
{
    QString s = name;
    const QString bad = QStringLiteral("[]:*?/\\");
    for (int i = 0; i < bad.size(); ++i)
        s.replace(bad.at(i), QLatin1Char('_'));
    s = s.trimmed();
    if (s.isEmpty())
        s = QStringLiteral("Sheet");
    if (s.size() > 31)
        s.truncate(31);
    return s;
}

int XlsxWriter::addSheet(const QString &name)
{
    Sheet s;
    QString base = sanitizeSheetName(name);
    QString candidate = base;
    int n = 2;
    bool clash = true;
    while (clash) {
        clash = false;
        for (int i = 0; i < m_sheets.size(); ++i)
            if (m_sheets.at(i).name.compare(candidate, Qt::CaseInsensitive) == 0)
                clash = true;
        if (clash) {
            const QString suffix = QStringLiteral(" (%1)").arg(n++);
            candidate = base.left(31 - suffix.size()) + suffix;
        }
    }
    s.name = candidate;
    m_sheets.append(s);
    return m_sheets.size() - 1;
}

void XlsxWriter::setCell(int sheet, int row, int col, const QVariant &value, Style style)
{
    if (sheet < 0 || sheet >= m_sheets.size())
        return;
    CellValue cv;
    cv.value = value;
    cv.style = style;
    m_sheets[sheet].cells[row][col] = cv;
}

void XlsxWriter::setColumnWidth(int sheet, int col, double width)
{
    if (sheet >= 0 && sheet < m_sheets.size())
        m_sheets[sheet].widths[col] = width;
}

void XlsxWriter::freezePanes(int sheet, int rows, int cols)
{
    if (sheet >= 0 && sheet < m_sheets.size()) {
        m_sheets[sheet].freezeRows = rows;
        m_sheets[sheet].freezeCols = cols;
    }
}

void XlsxWriter::setAutoFilter(int sheet, int firstRow, int firstCol, int lastRow, int lastCol)
{
    if (sheet >= 0 && sheet < m_sheets.size())
        m_sheets[sheet].autoFilter = cellRef(firstRow, firstCol) + QLatin1Char(':') + cellRef(lastRow, lastCol);
}

void XlsxWriter::mergeCells(int sheet, int firstRow, int firstCol, int lastRow, int lastCol)
{
    if (sheet >= 0 && sheet < m_sheets.size())
        m_sheets[sheet].merges.append(cellRef(firstRow, firstCol) + QLatin1Char(':') + cellRef(lastRow, lastCol));
}

QByteArray XlsxWriter::sheetXml(const Sheet &s, QHash<QString, int> *sst, QStringList *sstList) const
{
    QString x;
    x += QLatin1String("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                       "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                       "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">");
    if (!s.cells.isEmpty()) {
        int maxCol = 0;
        for (QMap<int, QMap<int, CellValue> >::const_iterator r = s.cells.constBegin(); r != s.cells.constEnd(); ++r)
            if (!r.value().isEmpty())
                maxCol = qMax(maxCol, (r.value().constEnd() - 1).key());
        x += QStringLiteral("<dimension ref=\"A1:%1\"/>").arg(cellRef((s.cells.constEnd() - 1).key(), maxCol));
    }
    x += QLatin1String("<sheetViews><sheetView workbookViewId=\"0\"");
    if (s.freezeRows > 0 || s.freezeCols > 0) {
        x += QLatin1String(">");
        QString pane = s.freezeRows > 0 && s.freezeCols > 0 ? QStringLiteral("bottomRight")
                     : s.freezeRows > 0 ? QStringLiteral("bottomLeft") : QStringLiteral("topRight");
        x += QStringLiteral("<pane");
        if (s.freezeCols > 0)
            x += QStringLiteral(" xSplit=\"%1\"").arg(s.freezeCols);
        if (s.freezeRows > 0)
            x += QStringLiteral(" ySplit=\"%1\"").arg(s.freezeRows);
        x += QStringLiteral(" topLeftCell=\"%1\" activePane=\"%2\" state=\"frozen\"/>")
                     .arg(cellRef(s.freezeRows, s.freezeCols), pane);
        x += QStringLiteral("<selection pane=\"%1\"/>").arg(pane);
        x += QLatin1String("</sheetView></sheetViews>");
    } else {
        x += QLatin1String("/></sheetViews>");
    }
    x += QLatin1String("<sheetFormatPr defaultRowHeight=\"15\"/>");
    if (!s.widths.isEmpty()) {
        x += QLatin1String("<cols>");
        for (QMap<int, double>::const_iterator it = s.widths.constBegin(); it != s.widths.constEnd(); ++it)
            x += QStringLiteral("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>")
                         .arg(it.key() + 1)
                         .arg(it.value(), 0, 'f', 2);
        x += QLatin1String("</cols>");
    }
    x += QLatin1String("<sheetData>");
    for (QMap<int, QMap<int, CellValue> >::const_iterator r = s.cells.constBegin(); r != s.cells.constEnd(); ++r) {
        x += QStringLiteral("<row r=\"%1\">").arg(r.key() + 1);
        for (QMap<int, CellValue>::const_iterator c = r.value().constBegin(); c != r.value().constEnd(); ++c) {
            const QString ref = cellRef(r.key(), c.key());
            const QVariant &v = c.value().value;
            const int style = c.value().style;
            const QString sAttr = style ? QStringLiteral(" s=\"%1\"").arg(style) : QString();
            if (!v.isValid() || v.isNull()) {
                if (style)
                    x += QStringLiteral("<c r=\"%1\"%2/>").arg(ref, sAttr);
                continue;
            }
            switch (int(v.type())) {
            case QVariant::Int:
            case QVariant::UInt:
            case QVariant::LongLong:
            case QVariant::ULongLong:
            case QVariant::Double:
                x += QStringLiteral("<c r=\"%1\"%2><v>%3</v></c>").arg(ref, sAttr, QString::number(v.toDouble(), 'g', 15));
                break;
            case QVariant::Bool:
                x += QStringLiteral("<c r=\"%1\"%2 t=\"b\"><v>%3</v></c>").arg(ref, sAttr, v.toBool() ? QStringLiteral("1") : QStringLiteral("0"));
                break;
            case QVariant::DateTime:
            case QVariant::Date: {
                const QDateTime dt = v.type() == QVariant::Date ? QDateTime(v.toDate(), QTime(0, 0)) : v.toDateTime();
                const QString st = style ? sAttr
                                         : QStringLiteral(" s=\"%1\"").arg(v.type() == QVariant::Date ? int(Date) : int(DateTime));
                x += QStringLiteral("<c r=\"%1\"%2><v>%3</v></c>")
                             .arg(ref, st, QString::number(ExcelUtil::dateTimeToSerial(dt), 'f', 8));
                break;
            }
            default: {
                const QString text = v.toString();
                int idx = sst->value(text, -1);
                if (idx < 0) {
                    idx = sstList->size();
                    sst->insert(text, idx);
                    sstList->append(text);
                }
                x += QStringLiteral("<c r=\"%1\"%2 t=\"s\"><v>%3</v></c>").arg(ref, sAttr).arg(idx);
                break;
            }
            }
        }
        x += QLatin1String("</row>");
    }
    x += QLatin1String("</sheetData>");
    if (!s.autoFilter.isEmpty())
        x += QStringLiteral("<autoFilter ref=\"%1\"/>").arg(s.autoFilter);
    if (!s.merges.isEmpty()) {
        x += QStringLiteral("<mergeCells count=\"%1\">").arg(s.merges.size());
        for (int i = 0; i < s.merges.size(); ++i)
            x += QStringLiteral("<mergeCell ref=\"%1\"/>").arg(s.merges.at(i));
        x += QLatin1String("</mergeCells>");
    }
    x += QLatin1String("<pageMargins left=\"0.7\" right=\"0.7\" top=\"0.75\" bottom=\"0.75\" header=\"0.3\" footer=\"0.3\"/>"
                       "</worksheet>");
    return x.toUtf8();
}

bool XlsxWriter::save(const QString &path, QString *error) const
{
    QList<Sheet> sheets = m_sheets.toList();
    if (sheets.isEmpty()) {
        Sheet s;
        s.name = QStringLiteral("Sheet1");
        sheets.append(s);
    }

    QHash<QString, int> sst;
    QStringList sstList;
    QList<QByteArray> sheetData;
    for (int i = 0; i < sheets.size(); ++i)
        sheetData.append(sheetXml(sheets.at(i), &sst, &sstList));

    QString contentTypes = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
            "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
            "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
            "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
            "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
            "<Override PartName=\"/xl/sharedStrings.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml\"/>"
            "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
            "<Override PartName=\"/docProps/app.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.extended-properties+xml\"/>");
    for (int i = 0; i < sheets.size(); ++i)
        contentTypes += QStringLiteral("<Override PartName=\"/xl/worksheets/sheet%1.xml\" "
                                       "ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>")
                                .arg(i + 1);
    contentTypes += QLatin1String("</Types>");

    const QString rootRels = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
            "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
            "<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties\" Target=\"docProps/app.xml\"/>"
            "</Relationships>");

    const QString now = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ssZ"));
    const QString core = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" "
            "xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:dcterms=\"http://purl.org/dc/terms/\" "
            "xmlns:dcmitype=\"http://purl.org/dc/dcmitype/\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">"
            "<dc:creator>roll-mgr</dc:creator>"
            "<dcterms:created xsi:type=\"dcterms:W3CDTF\">%1</dcterms:created>"
            "<dcterms:modified xsi:type=\"dcterms:W3CDTF\">%1</dcterms:modified>"
            "</cp:coreProperties>").arg(now);
    const QString app = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/extended-properties\">"
            "<Application>roll-mgr</Application></Properties>");

    QString workbook = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
            "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
            "<bookViews><workbookView/></bookViews><sheets>");
    QString wbRels = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">");
    for (int i = 0; i < sheets.size(); ++i) {
        workbook += QStringLiteral("<sheet name=\"%1\" sheetId=\"%2\" r:id=\"rId%2\"/>")
                            .arg(xmlEscape(sheets.at(i).name))
                            .arg(i + 1);
        wbRels += QStringLiteral("<Relationship Id=\"rId%1\" "
                                 "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" "
                                 "Target=\"worksheets/sheet%1.xml\"/>")
                          .arg(i + 1);
    }
    workbook += QLatin1String("</sheets>");
    // autofilter ranges need a defined name to be recognised by Excel
    QString names;
    for (int i = 0; i < sheets.size(); ++i) {
        if (sheets.at(i).autoFilter.isEmpty())
            continue;
        QString range = sheets.at(i).autoFilter;
        const int colon = range.indexOf(QLatin1Char(':'));
        const QString a = range.left(colon);
        const QString b = range.mid(colon + 1);
        const QString abs = QStringLiteral("$%1$%2:$%3$%4")
                                    .arg(ExcelUtil::columnName(ExcelUtil::columnIndex(a)))
                                    .arg(ExcelUtil::rowIndex(a) + 1)
                                    .arg(ExcelUtil::columnName(ExcelUtil::columnIndex(b)))
                                    .arg(ExcelUtil::rowIndex(b) + 1);
        names += QStringLiteral("<definedName name=\"_xlnm._FilterDatabase\" localSheetId=\"%1\" hidden=\"1\">'%2'!%3</definedName>")
                         .arg(i)
                         .arg(xmlEscape(sheets.at(i).name).replace(QLatin1String("'"), QLatin1String("''")))
                         .arg(abs);
    }
    if (!names.isEmpty())
        workbook += QStringLiteral("<definedNames>") + names + QStringLiteral("</definedNames>");
    workbook += QLatin1String("</workbook>");
    const int n = sheets.size();
    wbRels += QStringLiteral("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>")
                      .arg(n + 1);
    wbRels += QStringLiteral("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings\" Target=\"sharedStrings.xml\"/>")
                      .arg(n + 2);
    wbRels += QLatin1String("</Relationships>");

    QString sstXml = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"%1\" uniqueCount=\"%1\">")
                             .arg(sstList.size());
    for (int i = 0; i < sstList.size(); ++i) {
        const QString &t = sstList.at(i);
        const bool preserve = !t.isEmpty() && (t.at(0).isSpace() || t.at(t.size() - 1).isSpace() || t.contains(QLatin1Char('\n')));
        sstXml += preserve ? QStringLiteral("<si><t xml:space=\"preserve\">") : QStringLiteral("<si><t>");
        sstXml += xmlEscape(t);
        sstXml += QLatin1String("</t></si>");
    }
    sstXml += QLatin1String("</sst>");

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    {
        // QZipWriter closes its device when done, so build the archive in memory.
        QZipWriter zip(&buffer);
        zip.setCompressionPolicy(QZipWriter::AutoCompress);
        zip.addFile(QStringLiteral("[Content_Types].xml"), contentTypes.toUtf8());
        zip.addFile(QStringLiteral("_rels/.rels"), rootRels.toUtf8());
        zip.addFile(QStringLiteral("docProps/core.xml"), core.toUtf8());
        zip.addFile(QStringLiteral("docProps/app.xml"), app.toUtf8());
        zip.addFile(QStringLiteral("xl/workbook.xml"), workbook.toUtf8());
        zip.addFile(QStringLiteral("xl/_rels/workbook.xml.rels"), wbRels.toUtf8());
        zip.addFile(QStringLiteral("xl/styles.xml"), QByteArray(kStyles));
        zip.addFile(QStringLiteral("xl/sharedStrings.xml"), sstXml.toUtf8());
        for (int i = 0; i < sheetData.size(); ++i)
            zip.addFile(QStringLiteral("xl/worksheets/sheet%1.xml").arg(i + 1), sheetData.at(i));
        zip.close();
        if (zip.status() != QZipWriter::NoError) {
            if (error)
                *error = QCoreApplication::translate("XlsxWriter", "Cannot create the workbook archive.");
            return false;
        }
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(buffer.data()) != buffer.data().size()) {
        if (error)
            *error = QCoreApplication::translate("XlsxWriter", "Cannot write file: %1").arg(file.errorString());
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (error)
            *error = QCoreApplication::translate("XlsxWriter", "Cannot write file: %1").arg(file.errorString());
        return false;
    }
    return true;
}
