#include "importprofile.h"
#include "excelutil.h"

#include <QCoreApplication>
#include <QRegularExpression>

#include <cmath>

// Generated, ASCII-only source of the default aliases (Chinese as UTF-8 escapes).
#include "importprofile_defaults.inc"

ImportProfile::ImportProfile()
{
    for (int f = 0; f < FieldCount; ++f)
        m_aliases[f] = defaultAliases(Field(f));
    m_formats = defaultTimestampFormats();
}

QString ImportProfile::fieldKey(Field f)
{
    switch (f) {
    case Identity: return QStringLiteral("identity");
    case Name: return QStringLiteral("name");
    case Title: return QStringLiteral("title");
    case Department: return QStringLiteral("department");
    case Timestamp: return QStringLiteral("timestamp");
    case Date: return QStringLiteral("date");
    case Time: return QStringLiteral("time");
    default: return QString();
    }
}

QString ImportProfile::fieldLabel(Field f)
{
    switch (f) {
    case Identity: return QCoreApplication::translate("ImportProfile", "Identity");
    case Name: return QCoreApplication::translate("ImportProfile", "Name");
    case Title: return QCoreApplication::translate("ImportProfile", "Title");
    case Department: return QCoreApplication::translate("ImportProfile", "Department");
    case Timestamp: return QCoreApplication::translate("ImportProfile", "Timestamp");
    case Date: return QCoreApplication::translate("ImportProfile", "Date");
    case Time: return QCoreApplication::translate("ImportProfile", "Time");
    default: return QString();
    }
}

QStringList ImportProfile::defaultAliases(Field f)
{
    return builtinAliases(f);
}

QStringList ImportProfile::defaultTimestampFormats()
{
    return builtinTimestampFormats();
}

QString ImportProfile::normalizeHeader(const QString &h)
{
    QString s = h.toLower();
    QString out;
    out.reserve(s.size());
    for (int i = 0; i < s.size(); ++i) {
        const QChar c = s.at(i);
        const ushort u = c.unicode();
        // full-width ASCII variants -> ASCII
        QChar n = (u >= 0xFF01 && u <= 0xFF5E) ? QChar(ushort(u - 0xFEE0)) : c;
        if (n.isSpace() || n == QLatin1Char('_') || n == QLatin1Char('-') || n == QLatin1Char('.')
                || n == QLatin1Char(':') || n == QLatin1Char('*') || n == QChar(0x3000))
            continue;
        out += n;
    }
    return out;
}

QVector<int> ImportProfile::detectColumns(const QStringList &headers) const
{
    QVector<int> cols(FieldCount, -1);
    QStringList norm;
    for (int i = 0; i < headers.size(); ++i)
        norm << normalizeHeader(headers.at(i));
    QVector<bool> used(headers.size(), false);

    // Identity only when configured explicitly; otherwise people are identified by name.
    if (!m_identityHeader.trimmed().isEmpty()) {
        const QString want = normalizeHeader(m_identityHeader);
        for (int i = 0; i < norm.size(); ++i) {
            if (norm.at(i) == want) {
                cols[Identity] = i;
                used[i] = true;
                break;
            }
        }
    }

    const Field exactOrder[] = { Timestamp, Date, Time, Name, Department, Title };
    for (int k = 0; k < 6; ++k) {
        const Field f = exactOrder[k];
        const QStringList al = m_aliases.value(f);
        for (int a = 0; a < al.size() && cols[f] < 0; ++a) {
            const QString want = normalizeHeader(al.at(a));
            if (want.isEmpty())
                continue;
            for (int i = 0; i < norm.size(); ++i) {
                if (!used[i] && norm.at(i) == want) {
                    cols[f] = i;
                    used[i] = true;
                    break;
                }
            }
        }
    }

    const Field containsOrder[] = { Timestamp, Date, Department, Title, Name, Time };
    for (int k = 0; k < 6; ++k) {
        const Field f = containsOrder[k];
        if (cols[f] >= 0)
            continue;
        // prefer the longest alias that is contained in a header
        int bestCol = -1;
        int bestLen = 0;
        const QStringList al = m_aliases.value(f);
        for (int a = 0; a < al.size(); ++a) {
            const QString want = normalizeHeader(al.at(a));
            if (want.size() < 2 || want.size() <= bestLen)
                continue;
            for (int i = 0; i < norm.size(); ++i) {
                if (!used[i] && norm.at(i).contains(want)) {
                    bestCol = i;
                    bestLen = want.size();
                    break;
                }
            }
        }
        if (bestCol >= 0) {
            cols[f] = bestCol;
            used[bestCol] = true;
        }
    }
    // A separate time column only makes sense together with a date column.
    if (cols[Timestamp] >= 0 && cols[Date] < 0 && cols[Time] >= 0) {
        cols[Time] = -1;
    }
    return cols;
}

static QString cleanDateString(const QString &in)
{
    QString s = in.simplified();
    // drop fractional seconds: "...:05.123" -> "...:05"
    static const QRegularExpression frac(QStringLiteral("(\\d{1,2}:\\d{2}:\\d{2})[\\.,]\\d+"));
    s.replace(frac, QStringLiteral("\\1"));
    // drop trailing time zone designators
    if (s.endsWith(QLatin1Char('Z')))
        s.chop(1);
    return s;
}

static bool isIntegral(double d)
{
    return std::fabs(d - std::floor(d)) < 1e-9;
}

static QDateTime fromCompactNumber(double d)
{
    if (!isIntegral(d))
        return QDateTime();
    const qint64 n = qint64(d);
    if (n >= 19000101LL && n <= 99991231LL) {
        const QDate date = QDate::fromString(QString::number(n), QStringLiteral("yyyyMMdd"));
        return date.isValid() ? QDateTime(date, QTime(0, 0)) : QDateTime();
    }
    if (n >= 19000101000000LL && n <= 99991231235959LL)
        return QDateTime::fromString(QString::number(n), QStringLiteral("yyyyMMddHHmmss"));
    return QDateTime();
}

QDateTime ImportProfile::parseTimestamp(const QVariant &v) const
{
    if (!v.isValid() || v.isNull())
        return QDateTime();
    const int t = v.userType();
    if (t == QMetaType::QDateTime)
        return v.toDateTime();
    if (t == QMetaType::QDate)
        return QDateTime(v.toDate(), QTime(0, 0));
    if (t == QMetaType::Double || t == QMetaType::Int || t == QMetaType::LongLong) {
        const double d = v.toDouble();
        if (d >= 19000101000000.0)
            return fromCompactNumber(d);
        if (d >= 19000101.0)
            return QDateTime(); // yyyyMMdd without a time is not a check-in time
        if (d > 0 && d < 2958466.0)
            return ExcelUtil::serialToDateTime(d);
        return QDateTime();
    }
    const QString s = cleanDateString(v.toString());
    if (s.isEmpty())
        return QDateTime();
    for (int i = 0; i < m_formats.size(); ++i) {
        const QString fmt = m_formats.at(i).trimmed();
        if (fmt.isEmpty())
            continue;
        const QDateTime dt = QDateTime::fromString(s, fmt);
        if (dt.isValid())
            return dt;
    }
    QDateTime iso = QDateTime::fromString(s, Qt::ISODate);
    if (iso.isValid())
        return iso;
    bool ok = false;
    const double d = s.toDouble(&ok);
    if (ok) {
        if (d >= 19000101000000.0)
            return fromCompactNumber(d);
        if (d > 20000 && d < 2958466.0) // plausible serial date (after 1954)
            return ExcelUtil::serialToDateTime(d);
    }
    return QDateTime();
}

QDate ImportProfile::parseDate(const QVariant &v) const
{
    if (!v.isValid() || v.isNull())
        return QDate();
    const int t = v.userType();
    if (t == QMetaType::QDateTime)
        return v.toDateTime().date();
    if (t == QMetaType::QDate)
        return v.toDate();
    if (t == QMetaType::Double || t == QMetaType::Int || t == QMetaType::LongLong) {
        const double d = v.toDouble();
        const QDateTime compact = fromCompactNumber(d);
        if (compact.isValid())
            return compact.date();
        return d > 0 ? ExcelUtil::serialToDateTime(d).date() : QDate();
    }
    const QString s = cleanDateString(v.toString());
    const QStringList fmts = builtinDateFormats();
    for (int i = 0; i < fmts.size(); ++i) {
        const QDate d = QDate::fromString(s, fmts.at(i));
        if (d.isValid())
            return d;
    }
    // a full timestamp in a date column
    for (int i = 0; i < m_formats.size(); ++i) {
        const QDateTime dt = QDateTime::fromString(s, m_formats.at(i).trimmed());
        if (dt.isValid())
            return dt.date();
    }
    return QDate::fromString(s, Qt::ISODate);
}

QTime ImportProfile::parseTime(const QVariant &v) const
{
    if (!v.isValid() || v.isNull())
        return QTime();
    const int t = v.userType();
    if (t == QMetaType::QDateTime)
        return v.toDateTime().time();
    if (t == QMetaType::QTime)
        return v.toTime();
    if (t == QMetaType::Double) {
        double d = v.toDouble();
        d -= std::floor(d);
        return ExcelUtil::serialToDateTime(40000.0 + d).time();
    }
    const QString s = cleanDateString(v.toString());
    const char *fmts[] = { "HH:mm:ss", "H:mm:ss", "HH:mm", "H:mm", "HHmmss", "HHmm" };
    for (int i = 0; i < 6; ++i) {
        const QTime tm = QTime::fromString(s, QLatin1String(fmts[i]));
        if (tm.isValid())
            return tm;
    }
    // "2026-12-29 08:31:00" in a time column
    const QDateTime dt = parseTimestamp(v);
    if (dt.isValid())
        return dt.time();
    return QTime();
}
