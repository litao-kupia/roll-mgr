#include "csvwriter.h"

#include <QCoreApplication>
#include <QSaveFile>

namespace CsvWriter {

QString escape(const QString &field)
{
    if (field.contains(QLatin1Char(',')) || field.contains(QLatin1Char('"')) || field.contains(QLatin1Char('\n'))
            || field.contains(QLatin1Char('\r'))) {
        QString f = field;
        f.replace(QLatin1String("\""), QLatin1String("\"\""));
        return QLatin1Char('"') + f + QLatin1Char('"');
    }
    return field;
}

bool write(const QString &path, const QList<QStringList> &rows, QString *error)
{
    QString text;
    for (int r = 0; r < rows.size(); ++r) {
        const QStringList &row = rows.at(r);
        for (int c = 0; c < row.size(); ++c) {
            if (c)
                text += QLatin1Char(',');
            text += escape(row.at(c));
        }
        text += QLatin1String("\r\n");
    }
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QCoreApplication::translate("XlsxWriter", "Cannot write file: %1").arg(f.errorString());
        return false;
    }
    f.write("\xEF\xBB\xBF");
    f.write(text.toUtf8());
    if (!f.commit()) {
        if (error)
            *error = QCoreApplication::translate("XlsxWriter", "Cannot write file: %1").arg(f.errorString());
        return false;
    }
    return true;
}

} // namespace CsvWriter
