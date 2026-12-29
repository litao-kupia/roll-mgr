#include "excelutil.h"

#include <cmath>

namespace ExcelUtil {

QDateTime serialToDateTime(double serial, bool date1904)
{
    if (date1904)
        serial += 1462.0;
    if (serial < 0 || serial > 2958466.0) // 9999-12-31
        return QDateTime();
    qint64 days = qint64(std::floor(serial));
    double frac = serial - double(days);
    qint64 msecs = qint64(frac * 86400000.0 + 0.5);
    // round to whole seconds (Excel stores times as binary fractions)
    msecs = ((msecs + 500) / 1000) * 1000;
    if (msecs >= 86400000) {
        msecs -= 86400000;
        ++days;
    }
    QDate base = days < 61 ? QDate(1899, 12, 31) : QDate(1899, 12, 30);
    if (days == 60) // the non-existent 1900-02-29
        days = 59;
    QDate d = base.addDays(days);
    return QDateTime(d, QTime(0, 0).addMSecs(int(msecs)));
}

double dateTimeToSerial(const QDateTime &dt)
{
    const QDate base(1899, 12, 30);
    double days = double(base.daysTo(dt.date()));
    if (days < 61)
        days -= 1;
    const QTime t = dt.time();
    double frac = (t.hour() * 3600.0 + t.minute() * 60.0 + t.second() + t.msec() / 1000.0) / 86400.0;
    return days + frac;
}

bool isBuiltinDateFormat(int id)
{
    return (id >= 14 && id <= 22) || (id >= 27 && id <= 36) || (id >= 45 && id <= 47)
            || (id >= 50 && id <= 58);
}

bool isDateFormatCode(const QString &code)
{
    // Only look at the first section (positive numbers).
    QString s;
    bool inQuote = false;
    for (int i = 0; i < code.size(); ++i) {
        const QChar c = code.at(i);
        if (inQuote) {
            if (c == QLatin1Char('"'))
                inQuote = false;
            continue;
        }
        if (c == QLatin1Char('"')) {
            inQuote = true;
            continue;
        }
        if (c == QLatin1Char('\\') || c == QLatin1Char('_') || c == QLatin1Char('*')) {
            ++i; // skip escaped / padding char
            continue;
        }
        if (c == QLatin1Char(';'))
            break;
        if (c == QLatin1Char('[')) {
            const int end = code.indexOf(QLatin1Char(']'), i);
            if (end < 0)
                break;
            const QString inner = code.mid(i + 1, end - i - 1).toLower();
            // elapsed time markers [h] [mm] [ss] are time formats
            if (!inner.isEmpty() && (inner.at(0) == QLatin1Char('h') || inner.at(0) == QLatin1Char('m')
                                     || inner.at(0) == QLatin1Char('s'))
                    && inner.count(inner.at(0)) == inner.size())
                s += inner;
            i = end;
            continue;
        }
        s += c.toLower();
    }
    s.remove(QStringLiteral("general"));
    for (int i = 0; i < s.size(); ++i) {
        const QChar c = s.at(i);
        if (c == QLatin1Char('y') || c == QLatin1Char('m') || c == QLatin1Char('d')
                || c == QLatin1Char('h') || c == QLatin1Char('s'))
            return true;
    }
    return false;
}

QString columnName(int col)
{
    QString out;
    ++col;
    while (col > 0) {
        const int rem = (col - 1) % 26;
        out.prepend(QChar(QLatin1Char('A').unicode() + rem));
        col = (col - 1) / 26;
    }
    return out;
}

int columnIndex(const QString &cellRef)
{
    int col = 0;
    bool any = false;
    for (int i = 0; i < cellRef.size(); ++i) {
        const QChar c = cellRef.at(i).toUpper();
        if (c >= QLatin1Char('A') && c <= QLatin1Char('Z')) {
            col = col * 26 + (c.unicode() - 'A' + 1);
            any = true;
        } else if (c == QLatin1Char('$')) {
            continue;
        } else {
            break;
        }
    }
    return any ? col - 1 : -1;
}

int rowIndex(const QString &cellRef)
{
    int row = 0;
    bool any = false;
    for (int i = 0; i < cellRef.size(); ++i) {
        const QChar c = cellRef.at(i);
        if (c.isDigit()) {
            row = row * 10 + c.digitValue();
            any = true;
        }
    }
    return any ? row - 1 : -1;
}

} // namespace ExcelUtil
