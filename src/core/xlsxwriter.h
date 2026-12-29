#ifndef ROLLMGR_XLSXWRITER_H
#define ROLLMGR_XLSXWRITER_H

#include <QHash>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVector>

// Small .xlsx writer with a fixed set of cell styles, enough for reports.
class XlsxWriter
{
public:
    enum Style {
        Default = 0,
        Header,     // bold, shaded, bordered
        Title,      // large bold
        Normal,     // green status cell
        Late,       // amber status cell
        Absent,     // red status cell
        Off,        // grey (non-working day)
        Cell,       // plain bordered cell
        DateTime,   // yyyy-mm-dd hh:mm:ss, bordered
        Percent,    // 0.0%, bordered
        Bold,       // bold, bordered
        Date,       // yyyy-mm-dd, bordered
        Muted,      // grey italic text, no border
        Number,     // centred number, bordered
        Excused,    // purple status cell (absence with a reason)
        StyleCount
    };

    XlsxWriter();

    int addSheet(const QString &name);
    void setCell(int sheet, int row, int col, const QVariant &value, Style style = Default);
    void setColumnWidth(int sheet, int col, double width);
    void freezePanes(int sheet, int rows, int cols);
    void setAutoFilter(int sheet, int firstRow, int firstCol, int lastRow, int lastCol);
    void mergeCells(int sheet, int firstRow, int firstCol, int lastRow, int lastCol);

    bool save(const QString &path, QString *error) const;

    static QString sanitizeSheetName(const QString &name);

private:
    struct CellValue
    {
        QVariant value;
        int style;
    };
    struct Sheet
    {
        Sheet() : freezeRows(0), freezeCols(0) {}
        QString name;
        QMap<int, QMap<int, CellValue> > cells;
        QMap<int, double> widths;
        int freezeRows;
        int freezeCols;
        QString autoFilter;
        QStringList merges;
    };

    QByteArray sheetXml(const Sheet &s, QHash<QString, int> *sst, QStringList *sstList) const;

    QVector<Sheet> m_sheets;
};

#endif
