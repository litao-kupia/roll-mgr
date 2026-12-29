#ifndef ROLLMGR_GRIDMODEL_H
#define ROLLMGR_GRIDMODEL_H

#include <QAbstractTableModel>
#include <QColor>
#include <QSortFilterProxyModel>
#include <QStringList>
#include <QVector>

// Status colour scheme shared by all views.
namespace StatusColors {
enum Kind { None = -1, Normal = 0, Late, Absent, Excused, OffDay, Pending, Repeat, Unregistered, Count };
QColor foreground(int kind);
QColor background(int kind);
}

// A light read-only table model: rows of display values with optional sort keys,
// per-cell colour kinds and a payload per row.
class GridModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Roles { SortRole = Qt::UserRole + 1, PayloadRole, FilterRole };

    struct Row
    {
        QVector<QVariant> cells;
        QVector<QVariant> sortKeys;     // optional, per column
        QVector<int> kinds;             // optional, per column (StatusColors::Kind)
        int rowKind;                    // text colour for the whole row (StatusColors::None = none)
        int filterKind;                 // category used by GridFilter::setRowFilter
        QVariant payload;
        QString filterText;             // extra text matched by the search box
        Row() : rowKind(StatusColors::None), filterKind(StatusColors::None) {}
    };

    explicit GridModel(QObject *parent = 0);

    void setHeaders(const QStringList &headers);
    void setRows(const QVector<Row> &rows);
    void setAlignment(int column, Qt::Alignment a);
    void setToolTips(const QStringList &tips) { m_tips = tips; }
    const Row &rowAt(int row) const { return m_rows.at(row); }

    int rowCount(const QModelIndex &parent = QModelIndex()) const;
    int columnCount(const QModelIndex &parent = QModelIndex()) const;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const;

private:
    QStringList m_headers;
    QStringList m_tips;
    QVector<Row> m_rows;
    QVector<Qt::Alignment> m_align;
};

// Sorting by SortRole, filtering by free text and an optional column value.
class GridFilter : public QSortFilterProxyModel
{
    Q_OBJECT
public:
    explicit GridFilter(QObject *parent = 0);
    void setText(const QString &text);
    void setColumnValue(int column, const QString &value); // empty value = no filter
    void setRowFilter(int kind);                          // StatusColors kind or None

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const;
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const;

private:
    QString m_text;
    int m_column;
    QString m_value;
    int m_kind;
};

#endif
