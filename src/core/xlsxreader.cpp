#include "xlsxreader.h"
#include "excelutil.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QSet>
#include <QXmlStreamReader>

#include <private/qzipreader_p.h>

namespace XlsxReader {

namespace {

struct Package
{
    QHash<QString, QString> names; // lower-case path -> real path
    QZipReader *zip;

    QByteArray file(const QString &path) const
    {
        QString p = path;
        while (p.startsWith(QLatin1Char('/')))
            p.remove(0, 1);
        const QString real = names.value(p.toLower());
        if (real.isEmpty())
            return QByteArray();
        return zip->fileData(real);
    }
    bool has(const QString &path) const
    {
        QString p = path;
        while (p.startsWith(QLatin1Char('/')))
            p.remove(0, 1);
        return names.contains(p.toLower());
    }
};

QString attr(const QXmlStreamReader &xml, const char *localName)
{
    const QXmlStreamAttributes attrs = xml.attributes();
    for (int i = 0; i < attrs.size(); ++i)
        if (attrs.at(i).name() == QLatin1String(localName))
            return attrs.at(i).value().toString();
    return QString();
}

// Relationship id attribute (r:id, whatever the prefix).
QString relId(const QXmlStreamReader &xml)
{
    const QXmlStreamAttributes attrs = xml.attributes();
    for (int i = 0; i < attrs.size(); ++i)
        if (attrs.at(i).name() == QLatin1String("id") && !attrs.at(i).namespaceUri().isEmpty())
            return attrs.at(i).value().toString();
    for (int i = 0; i < attrs.size(); ++i)
        if (attrs.at(i).qualifiedName().toString().endsWith(QLatin1String(":id")))
            return attrs.at(i).value().toString();
    return QString();
}

QString resolve(const QString &baseDir, const QString &target)
{
    if (target.startsWith(QLatin1Char('/')))
        return QDir::cleanPath(target.mid(1));
    return QDir::cleanPath(baseDir + QLatin1Char('/') + target);
}

QString dirOf(const QString &path)
{
    const int i = path.lastIndexOf(QLatin1Char('/'));
    return i < 0 ? QString() : path.left(i);
}

struct Rel
{
    QString target;
    QString type;
};

QHash<QString, Rel> readRels(const Package &pkg, const QString &partPath)
{
    QHash<QString, Rel> rels;
    const QString dir = dirOf(partPath);
    const QString fileName = partPath.mid(partPath.lastIndexOf(QLatin1Char('/')) + 1);
    const QString relsPath = (dir.isEmpty() ? QString() : dir + QLatin1Char('/')) + QStringLiteral("_rels/") + fileName
            + QStringLiteral(".rels");
    QXmlStreamReader xml(pkg.file(relsPath));
    while (!xml.atEnd()) {
        if (xml.readNext() == QXmlStreamReader::StartElement && xml.name() == QLatin1String("Relationship")) {
            Rel r;
            const QString mode = attr(xml, "TargetMode");
            if (mode.compare(QLatin1String("External"), Qt::CaseInsensitive) == 0)
                continue;
            r.target = resolve(dir, attr(xml, "Target"));
            r.type = attr(xml, "Type");
            rels.insert(attr(xml, "Id"), r);
        }
    }
    return rels;
}

QString findRelByType(const QHash<QString, Rel> &rels, const char *suffix)
{
    for (QHash<QString, Rel>::const_iterator it = rels.constBegin(); it != rels.constEnd(); ++it)
        if (it.value().type.endsWith(QLatin1String(suffix)))
            return it.value().target;
    return QString();
}

QStringList readSharedStrings(const QByteArray &data)
{
    QStringList out;
    QXmlStreamReader xml(data);
    QString current;
    bool inSi = false;
    int skipDepth = 0; // inside <rPh> / <phoneticPr>
    while (!xml.atEnd()) {
        const QXmlStreamReader::TokenType tt = xml.readNext();
        if (tt == QXmlStreamReader::StartElement) {
            if (xml.name() == QLatin1String("si")) {
                inSi = true;
                current.clear();
            } else if (xml.name() == QLatin1String("rPh") || xml.name() == QLatin1String("phoneticPr")) {
                ++skipDepth;
            } else if (inSi && skipDepth == 0 && xml.name() == QLatin1String("t")) {
                current += xml.readElementText(QXmlStreamReader::IncludeChildElements);
            }
        } else if (tt == QXmlStreamReader::EndElement) {
            if (xml.name() == QLatin1String("si")) {
                out.append(current);
                inSi = false;
            } else if (xml.name() == QLatin1String("rPh") || xml.name() == QLatin1String("phoneticPr")) {
                --skipDepth;
            }
        }
    }
    return out;
}

// Returns, per cellXfs index, whether the style is a date/time format.
QVector<bool> readDateStyles(const QByteArray &data)
{
    QVector<bool> out;
    QHash<int, QString> customFormats;
    QXmlStreamReader xml(data);
    bool inCellXfs = false;
    while (!xml.atEnd()) {
        const QXmlStreamReader::TokenType tt = xml.readNext();
        if (tt == QXmlStreamReader::StartElement) {
            if (xml.name() == QLatin1String("numFmt")) {
                customFormats.insert(attr(xml, "numFmtId").toInt(), attr(xml, "formatCode"));
            } else if (xml.name() == QLatin1String("cellXfs")) {
                inCellXfs = true;
            } else if (inCellXfs && xml.name() == QLatin1String("xf")) {
                const int id = attr(xml, "numFmtId").toInt();
                bool isDate;
                if (customFormats.contains(id))
                    isDate = ExcelUtil::isDateFormatCode(customFormats.value(id));
                else
                    isDate = ExcelUtil::isBuiltinDateFormat(id);
                out.append(isDate);
            }
        } else if (tt == QXmlStreamReader::EndElement && xml.name() == QLatin1String("cellXfs")) {
            inCellXfs = false;
        }
    }
    return out;
}

QString readInlineString(QXmlStreamReader &xml)
{
    // positioned on <is>
    QString s;
    int depth = 1;
    int skip = 0;
    while (!xml.atEnd() && depth > 0) {
        const QXmlStreamReader::TokenType tt = xml.readNext();
        if (tt == QXmlStreamReader::StartElement) {
            ++depth;
            if (xml.name() == QLatin1String("rPh"))
                ++skip;
            else if (xml.name() == QLatin1String("t") && skip == 0) {
                s += xml.readElementText(QXmlStreamReader::IncludeChildElements);
                --depth;
            }
        } else if (tt == QXmlStreamReader::EndElement) {
            --depth;
            if (xml.name() == QLatin1String("rPh"))
                --skip;
        }
    }
    return s;
}

void readSheet(const QByteArray &data, const QStringList &sst, const QVector<bool> &dateStyles, bool date1904,
               SheetData *sheet)
{
    QXmlStreamReader xml(data);
    int rowIdx = -1;
    int colIdx = -1;
    while (!xml.atEnd()) {
        const QXmlStreamReader::TokenType tt = xml.readNext();
        if (tt != QXmlStreamReader::StartElement)
            continue;
        if (xml.name() == QLatin1String("row")) {
            const QString r = attr(xml, "r");
            rowIdx = r.isEmpty() ? rowIdx + 1 : r.toInt() - 1;
            colIdx = -1;
        } else if (xml.name() == QLatin1String("c")) {
            const QString ref = attr(xml, "r");
            if (!ref.isEmpty()) {
                colIdx = ExcelUtil::columnIndex(ref);
                const int rr = ExcelUtil::rowIndex(ref);
                if (rr >= 0)
                    rowIdx = rr;
            } else {
                ++colIdx;
            }
            if (rowIdx < 0)
                rowIdx = 0;
            const QString t = attr(xml, "t");
            const QString sAttr = attr(xml, "s");
            const int style = sAttr.isEmpty() ? 0 : sAttr.toInt();
            QString v;
            QString inlineText;
            bool hasInline = false;
            // read children of <c>
            while (!xml.atEnd()) {
                const QXmlStreamReader::TokenType ct = xml.readNext();
                if (ct == QXmlStreamReader::EndElement && xml.name() == QLatin1String("c"))
                    break;
                if (ct == QXmlStreamReader::StartElement) {
                    if (xml.name() == QLatin1String("v")) {
                        v = xml.readElementText();
                    } else if (xml.name() == QLatin1String("is")) {
                        inlineText = readInlineString(xml);
                        hasInline = true;
                    } else {
                        xml.skipCurrentElement();
                    }
                }
            }
            QVariant value;
            if (t == QLatin1String("s")) {
                bool ok = false;
                const int idx = v.toInt(&ok);
                if (ok && idx >= 0 && idx < sst.size())
                    value = sst.at(idx);
            } else if (t == QLatin1String("inlineStr")) {
                value = hasInline ? inlineText : v;
            } else if (t == QLatin1String("str") || t == QLatin1String("e")) {
                value = v;
            } else if (t == QLatin1String("b")) {
                value = (v == QLatin1String("1") || v.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0);
            } else if (t == QLatin1String("d")) {
                QDateTime dt = QDateTime::fromString(v.left(19), Qt::ISODate);
                value = dt.isValid() ? QVariant(dt) : QVariant(v);
            } else if (!v.isEmpty()) {
                bool ok = false;
                const double d = v.toDouble(&ok);
                if (!ok) {
                    value = v;
                } else if (style >= 0 && style < dateStyles.size() && dateStyles.at(style)) {
                    const QDateTime dt = ExcelUtil::serialToDateTime(d, date1904);
                    value = dt.isValid() ? QVariant(dt) : QVariant(d);
                } else {
                    value = d;
                }
            } else if (hasInline) {
                value = inlineText;
            }
            if (value.isValid() && colIdx >= 0 && rowIdx < 2000000 && colIdx < 16384)
                sheet->setCell(rowIdx, colIdx, value);
        }
    }
}

} // namespace

bool read(const QString &path, QList<SheetData> *sheets, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "Cannot open file: %1").arg(f.errorString());
        return false;
    }
    QZipReader zip(&f);
    if (!zip.isReadable() || zip.status() != QZipReader::NoError) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "The file is not a valid .xlsx workbook.");
        return false;
    }
    Package pkg;
    pkg.zip = &zip;
    const auto infos = zip.fileInfoList();  // QList in Qt 5.4, QVector in later versions
    for (int i = 0; i < infos.size(); ++i)
        pkg.names.insert(infos.at(i).filePath.toLower(), infos.at(i).filePath);

    QString workbookPath;
    {
        QXmlStreamReader xml(pkg.file(QStringLiteral("_rels/.rels")));
        while (!xml.atEnd()) {
            if (xml.readNext() == QXmlStreamReader::StartElement && xml.name() == QLatin1String("Relationship")
                    && attr(xml, "Type").endsWith(QLatin1String("/officeDocument")))
                workbookPath = resolve(QString(), attr(xml, "Target"));
        }
    }
    if (workbookPath.isEmpty() || !pkg.has(workbookPath))
        workbookPath = QStringLiteral("xl/workbook.xml");
    if (!pkg.has(workbookPath)) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "The file is not a valid .xlsx workbook.");
        return false;
    }

    const QHash<QString, Rel> rels = readRels(pkg, workbookPath);
    const QString wbDir = dirOf(workbookPath);

    QString sstPath = findRelByType(rels, "/sharedStrings");
    if (sstPath.isEmpty())
        sstPath = wbDir + QStringLiteral("/sharedStrings.xml");
    QString stylesPath = findRelByType(rels, "/styles");
    if (stylesPath.isEmpty())
        stylesPath = wbDir + QStringLiteral("/styles.xml");

    const QStringList sst = readSharedStrings(pkg.file(sstPath));
    const QVector<bool> dateStyles = readDateStyles(pkg.file(stylesPath));

    struct SheetRef
    {
        QString name;
        QString path;
    };
    QList<SheetRef> refs;
    bool date1904 = false;
    {
        QXmlStreamReader xml(pkg.file(workbookPath));
        while (!xml.atEnd()) {
            if (xml.readNext() != QXmlStreamReader::StartElement)
                continue;
            if (xml.name() == QLatin1String("workbookPr")) {
                const QString v = attr(xml, "date1904");
                date1904 = (v == QLatin1String("1") || v.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0);
            } else if (xml.name() == QLatin1String("sheet")) {
                SheetRef ref;
                ref.name = attr(xml, "name");
                const Rel r = rels.value(relId(xml));
                ref.path = r.target;
                // skip chartsheets / dialog sheets
                if (!ref.path.isEmpty() && r.type.endsWith(QLatin1String("/worksheet")))
                    refs.append(ref);
                else if (!ref.path.isEmpty() && r.type.isEmpty())
                    refs.append(ref);
            }
        }
    }
    if (refs.isEmpty()) {
        // Fallback: enumerate worksheets directly
        QStringList found;
        for (QHash<QString, QString>::const_iterator it = pkg.names.constBegin(); it != pkg.names.constEnd(); ++it)
            if (it.key().startsWith(QLatin1String("xl/worksheets/")) && it.key().endsWith(QLatin1String(".xml")))
                found.append(it.value());
        found.sort();
        for (int i = 0; i < found.size(); ++i) {
            SheetRef ref;
            ref.name = QStringLiteral("Sheet%1").arg(i + 1);
            ref.path = found.at(i);
            refs.append(ref);
        }
    }

    sheets->clear();
    for (int i = 0; i < refs.size(); ++i) {
        SheetData sheet;
        sheet.name = refs.at(i).name;
        readSheet(pkg.file(refs.at(i).path), sst, dateStyles, date1904, &sheet);
        sheet.trim();
        sheets->append(sheet);
    }
    if (sheets->isEmpty()) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "The workbook contains no worksheets.");
        return false;
    }
    return true;
}

} // namespace XlsxReader
