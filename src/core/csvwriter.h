#ifndef ROLLMGR_CSVWRITER_H
#define ROLLMGR_CSVWRITER_H

#include <QList>
#include <QString>
#include <QStringList>

namespace CsvWriter {

// Writes UTF-8 with BOM so that Excel opens Chinese text correctly.
bool write(const QString &path, const QList<QStringList> &rows, QString *error);
QString escape(const QString &field);

} // namespace CsvWriter

#endif
