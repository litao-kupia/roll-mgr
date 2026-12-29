#ifndef ROLLMGR_IMPORTER_H
#define ROLLMGR_IMPORTER_H

#include "importprofile.h"
#include "sheetdata.h"
#include "types.h"

#include <QList>

struct ImportIssue
{
    int row;            // 1-based row number in the source sheet
    QString message;
};

struct ImportResultSet
{
    ImportResultSet() : dataRows(0) {}
    QVector<CheckinRecord> records;
    QList<ImportIssue> issues;
    int dataRows;       // non-empty rows below the header
};

namespace Importer {

QStringList headers(const SheetData &sheet, int headerRow);
QString cellText(const QVariant &v);

// Convert sheet rows into check-in records using the column mapping
// (indices per ImportProfile::Field, -1 = unmapped).
ImportResultSet build(const SheetData &sheet, int headerRow, const QVector<int> &columns,
                      const ImportProfile &profile);

// Mapping is usable when a name and a time source (timestamp, or date + time) are present.
bool mappingIsComplete(const QVector<int> &columns, QString *missing = 0);

} // namespace Importer

#endif
