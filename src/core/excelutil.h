#ifndef ROLLMGR_EXCELUTIL_H
#define ROLLMGR_EXCELUTIL_H

#include <QDateTime>
#include <QString>

namespace ExcelUtil {

// Excel serial date/time (days since 1899-12-30, with the 1900 leap-year quirk).
QDateTime serialToDateTime(double serial, bool date1904 = false);
double dateTimeToSerial(const QDateTime &dt);

// True if a number format code ("yyyy-mm-dd", "[h]:mm", ...) displays a date or time.
bool isDateFormatCode(const QString &code);
// True for built-in number format ids that are dates/times (incl. CJK locale ids).
bool isBuiltinDateFormat(int id);

// 0 -> "A", 25 -> "Z", 26 -> "AA"
QString columnName(int col);
// "AB12" -> 27 (column index, 0-based); -1 if no letters.
int columnIndex(const QString &cellRef);
// "AB12" -> 11 (row index, 0-based); -1 if no digits.
int rowIndex(const QString &cellRef);

} // namespace ExcelUtil

#endif
