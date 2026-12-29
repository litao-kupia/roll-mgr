#include "importer.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>

namespace Importer {

QString cellText(const QVariant &v)
{
    if (!v.isValid() || v.isNull())
        return QString();
    switch (v.userType()) {
    case QMetaType::Double: {
        const double d = v.toDouble();
        if (std::fabs(d - std::floor(d)) < 1e-9 && std::fabs(d) < 1e15)
            return QString::number(qint64(d));
        return QString::number(d, 'g', 15);
    }
    case QMetaType::QDateTime: {
        const QDateTime dt = v.toDateTime();
        if (dt.time() == QTime(0, 0))
            return dt.toString(QStringLiteral("yyyy-MM-dd"));
        return dt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    }
    case QMetaType::QDate:
        return v.toDate().toString(QStringLiteral("yyyy-MM-dd"));
    case QMetaType::Bool:
        return v.toBool() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    default:
        return v.toString().simplified();
    }
}

QStringList headers(const SheetData &sheet, int headerRow)
{
    QStringList out;
    const int n = sheet.columnCount();
    for (int c = 0; c < n; ++c) {
        QString h = cellText(sheet.cell(headerRow, c));
        out << h;
    }
    return out;
}

bool mappingIsComplete(const QVector<int> &columns, QString *missing)
{
    QStringList miss;
    if (columns.value(ImportProfile::Name, -1) < 0)
        miss << ImportProfile::fieldLabel(ImportProfile::Name);
    const bool hasTs = columns.value(ImportProfile::Timestamp, -1) >= 0;
    const bool hasDateTime = columns.value(ImportProfile::Date, -1) >= 0 && columns.value(ImportProfile::Time, -1) >= 0;
    if (!hasTs && !hasDateTime)
        miss << ImportProfile::fieldLabel(ImportProfile::Timestamp);
    if (missing)
        *missing = miss.join(QStringLiteral(", "));
    return miss.isEmpty();
}

ImportResultSet build(const SheetData &sheet, int headerRow, const QVector<int> &columns, const ImportProfile &profile)
{
    ImportResultSet res;
    const QStringList hdr = headers(sheet, headerRow);
    const int colIdentity = columns.value(ImportProfile::Identity, -1);
    const int colName = columns.value(ImportProfile::Name, -1);
    const int colTitle = columns.value(ImportProfile::Title, -1);
    const int colDept = columns.value(ImportProfile::Department, -1);
    const int colTs = columns.value(ImportProfile::Timestamp, -1);
    const int colDate = columns.value(ImportProfile::Date, -1);
    const int colTime = columns.value(ImportProfile::Time, -1);

    QVector<bool> mapped(hdr.size(), false);
    for (int i = 0; i < columns.size(); ++i)
        if (columns.at(i) >= 0 && columns.at(i) < mapped.size())
            mapped[columns.at(i)] = true;

    for (int r = headerRow + 1; r < sheet.rows.size(); ++r) {
        const QVector<QVariant> &row = sheet.rows.at(r);
        bool empty = true;
        for (int c = 0; c < row.size() && empty; ++c)
            if (!cellText(row.at(c)).isEmpty())
                empty = false;
        if (empty)
            continue;
        ++res.dataRows;

        CheckinRecord rec;
        rec.name = cellText(sheet.cell(r, colName));
        rec.title = cellText(sheet.cell(r, colTitle));
        rec.department = cellText(sheet.cell(r, colDept));
        rec.key = colIdentity >= 0 ? cellText(sheet.cell(r, colIdentity)) : rec.name;
        if (rec.name.isEmpty() && colIdentity >= 0)
            rec.name = rec.key;

        QDateTime ts;
        QString rawTime;
        if (colTs >= 0) {
            const QVariant v = sheet.cell(r, colTs);
            rawTime = cellText(v);
            ts = profile.parseTimestamp(v);
            if (!ts.isValid() && colDate >= 0) {
                // the "timestamp" column holds only a time of day
                const QTime t = profile.parseTime(v);
                const QDate d = profile.parseDate(sheet.cell(r, colDate));
                if (t.isValid() && d.isValid())
                    ts = QDateTime(d, t);
            }
        } else if (colDate >= 0 && colTime >= 0) {
            const QDate d = profile.parseDate(sheet.cell(r, colDate));
            const QTime t = profile.parseTime(sheet.cell(r, colTime));
            rawTime = cellText(sheet.cell(r, colDate)) + QLatin1Char(' ') + cellText(sheet.cell(r, colTime));
            if (d.isValid() && t.isValid())
                ts = QDateTime(d, t);
        }

        if (rec.key.isEmpty()) {
            ImportIssue issue;
            issue.row = r + 1;
            issue.message = QCoreApplication::translate("Importer", "Missing name");
            res.issues.append(issue);
            continue;
        }
        if (!ts.isValid()) {
            ImportIssue issue;
            issue.row = r + 1;
            issue.message = rawTime.trimmed().isEmpty()
                    ? QCoreApplication::translate("Importer", "Missing check-in time")
                    : QCoreApplication::translate("Importer", "Unrecognized time \"%1\"").arg(rawTime.trimmed());
            res.issues.append(issue);
            continue;
        }
        // whole seconds only
        ts = QDateTime(ts.date(), QTime(ts.time().hour(), ts.time().minute(), ts.time().second()));
        rec.timestamp = ts;

        QJsonObject extra;
        for (int c = 0; c < hdr.size(); ++c) {
            if (mapped.at(c))
                continue;
            const QString value = cellText(sheet.cell(r, c));
            if (value.isEmpty())
                continue;
            const QString key = hdr.at(c).isEmpty() ? QStringLiteral("Column %1").arg(c + 1) : hdr.at(c);
            extra.insert(key, value);
        }
        if (!extra.isEmpty())
            rec.extraJson = QString::fromUtf8(QJsonDocument(extra).toJson(QJsonDocument::Compact));
        res.records.append(rec);
    }
    return res;
}

} // namespace Importer
