#ifndef ROLLMGR_SHEETDATA_H
#define ROLLMGR_SHEETDATA_H

#include <QString>
#include <QVariant>
#include <QVector>

// A raw grid of cell values read from a spreadsheet or text file.
// Cell values are QString, double, bool, QDateTime or invalid (empty).
struct SheetData
{
    QString name;
    QVector<QVector<QVariant> > rows;

    int columnCount() const
    {
        int n = 0;
        for (int i = 0; i < rows.size(); ++i)
            n = qMax(n, rows.at(i).size());
        return n;
    }
    QVariant cell(int row, int col) const
    {
        if (row < 0 || row >= rows.size())
            return QVariant();
        const QVector<QVariant> &r = rows.at(row);
        return col >= 0 && col < r.size() ? r.at(col) : QVariant();
    }
    void setCell(int row, int col, const QVariant &v)
    {
        if (row < 0 || col < 0)
            return;
        if (rows.size() <= row)
            rows.resize(row + 1);
        QVector<QVariant> &r = rows[row];
        if (r.size() <= col)
            r.resize(col + 1);
        r[col] = v;
    }
    // Drop trailing completely-empty rows.
    void trim()
    {
        while (!rows.isEmpty()) {
            const QVector<QVariant> &r = rows.last();
            bool empty = true;
            for (int i = 0; i < r.size() && empty; ++i)
                if (r.at(i).isValid() && !r.at(i).toString().trimmed().isEmpty())
                    empty = false;
            if (!empty)
                break;
            rows.removeLast();
        }
    }
};

struct ReadOptions
{
    ReadOptions() {}
    QString encoding;   // text files: empty/"auto", or a codec name such as "UTF-8", "GB18030"
};

#endif
