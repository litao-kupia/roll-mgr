#include "csvreader.h"
#include "textcodecs.h"

#include <QCoreApplication>

namespace CsvReader {

QChar detectDelimiter(const QString &text)
{
    const QChar candidates[] = { QLatin1Char(','), QLatin1Char('\t'), QLatin1Char(';'), QLatin1Char('|') };
    int counts[4] = { 0, 0, 0, 0 };
    bool inQuote = false;
    for (int i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (c == QLatin1Char('"')) {
            inQuote = !inQuote;
            continue;
        }
        if (!inQuote && (c == QLatin1Char('\n') || c == QLatin1Char('\r')))
            break;
        if (inQuote)
            continue;
        for (int k = 0; k < 4; ++k)
            if (c == candidates[k])
                ++counts[k];
    }
    int best = 0;
    for (int k = 1; k < 4; ++k)
        if (counts[k] > counts[best])
            best = k;
    return candidates[best];
}

SheetData parse(const QString &text, QChar delimiter)
{
    if (delimiter.isNull())
        delimiter = detectDelimiter(text);
    SheetData sheet;
    QVector<QVariant> row;
    QString field;
    bool inQuote = false;
    bool fieldQuoted = false;
    bool anyContent = false;

    const int n = text.size();
    for (int i = 0; i < n; ++i) {
        const QChar c = text.at(i);
        if (inQuote) {
            if (c == QLatin1Char('"')) {
                if (i + 1 < n && text.at(i + 1) == QLatin1Char('"')) {
                    field += QLatin1Char('"');
                    ++i;
                } else {
                    inQuote = false;
                }
            } else {
                field += c;
            }
            continue;
        }
        if (c == QLatin1Char('"') && field.trimmed().isEmpty() && !fieldQuoted) {
            inQuote = true;
            fieldQuoted = true;
            field.clear();
            anyContent = true;
        } else if (c == delimiter) {
            row.append(fieldQuoted ? QVariant(field) : (field.trimmed().isEmpty() ? QVariant() : QVariant(field.trimmed())));
            field.clear();
            fieldQuoted = false;
            anyContent = true;
        } else if (c == QLatin1Char('\r') || c == QLatin1Char('\n')) {
            if (c == QLatin1Char('\r') && i + 1 < n && text.at(i + 1) == QLatin1Char('\n'))
                ++i;
            if (anyContent || !field.isEmpty()) {
                row.append(fieldQuoted ? QVariant(field) : (field.trimmed().isEmpty() ? QVariant() : QVariant(field.trimmed())));
            }
            sheet.rows.append(row);
            row.clear();
            field.clear();
            fieldQuoted = false;
            anyContent = false;
        } else {
            field += c;
            anyContent = true;
        }
    }
    if (anyContent || !field.isEmpty()) {
        row.append(fieldQuoted ? QVariant(field) : (field.trimmed().isEmpty() ? QVariant() : QVariant(field.trimmed())));
        sheet.rows.append(row);
    }
    sheet.trim();
    return sheet;
}

bool read(const QByteArray &bytes, const ReadOptions &opts, SheetData *out, QString *error)
{
    Q_UNUSED(error);
    QString enc;
    const QString text = TextCodecs::decode(bytes, opts.encoding, &enc);
    *out = parse(text);
    out->name = QStringLiteral("CSV");
    return true;
}

} // namespace CsvReader
