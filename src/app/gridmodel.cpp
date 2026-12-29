#include "gridmodel.h"
#include "types.h"

#include <QDate>
#include <QDateTime>

namespace StatusColors {

QColor foreground(int kind)
{
    switch (kind) {
    case Normal: return QColor(0x1B, 0x5E, 0x20);
    case Late: return QColor(0x8A, 0x4B, 0x00);
    case Absent: return QColor(0xB7, 0x1C, 0x1C);
    case Excused: return QColor(0x5E, 0x2A, 0x84);
    case OffDay: return QColor(0x75, 0x75, 0x75);
    case Pending: return QColor(0x0D, 0x47, 0xA1);
    case Repeat: return QColor(0x9E, 0x9E, 0x9E);
    case Unregistered: return QColor(0x6D, 0x4C, 0x41);
    default: return QColor();
    }
}

QColor background(int kind)
{
    switch (kind) {
    case Normal: return QColor(0xE8, 0xF5, 0xE9);
    case Late: return QColor(0xFF, 0xF3, 0xD6);
    case Absent: return QColor(0xFD, 0xE7, 0xE7);
    case Excused: return QColor(0xF1, 0xE7, 0xFA);
    case OffDay: return QColor(0xF3, 0xF3, 0xF3);
    case Pending: return QColor(0xE3, 0xF0, 0xFD);
    default: return QColor();
    }
}

} // namespace StatusColors

GridModel::GridModel(QObject *parent) : QAbstractTableModel(parent) {}

void GridModel::setHeaders(const QStringList &headers)
{
    beginResetModel();
    m_headers = headers;
    m_align.resize(headers.size());
    endResetModel();
}

void GridModel::setRows(const QVector<Row> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

void GridModel::setAlignment(int column, Qt::Alignment a)
{
    if (column >= m_align.size())
        m_align.resize(column + 1);
    m_align[column] = a;
}

int GridModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int GridModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_headers.size();
}

QVariant GridModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();
    const Row &r = m_rows.at(index.row());
    const int c = index.column();
    switch (role) {
    case Qt::DisplayRole:
    case Qt::ToolTipRole:
        return c < r.cells.size() ? r.cells.at(c) : QVariant();
    case SortRole:
        if (c < r.sortKeys.size() && r.sortKeys.at(c).isValid())
            return r.sortKeys.at(c);
        return c < r.cells.size() ? r.cells.at(c) : QVariant();
    case Qt::ForegroundRole: {
        const int k = c < r.kinds.size() && r.kinds.at(c) >= 0 ? r.kinds.at(c) : r.rowKind;
        const QColor col = StatusColors::foreground(k);
        return col.isValid() ? QVariant(col) : QVariant();
    }
    case Qt::BackgroundRole: {
        const int k = c < r.kinds.size() ? r.kinds.at(c) : StatusColors::None;
        const QColor col = StatusColors::background(k);
        return col.isValid() ? QVariant(col) : QVariant();
    }
    case Qt::TextAlignmentRole:
        if (c < m_align.size() && m_align.at(c) != 0)
            return int(m_align.at(c));
        return int(Qt::AlignLeft | Qt::AlignVCenter);
    case PayloadRole:
        return r.payload;
    default:
        return QVariant();
    }
}

QVariant GridModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && section < m_headers.size()) {
        if (role == Qt::DisplayRole)
            return m_headers.at(section);
        if (role == Qt::ToolTipRole && section < m_tips.size() && !m_tips.at(section).isEmpty())
            return m_tips.at(section);
    }
    if (orientation == Qt::Vertical && role == Qt::DisplayRole)
        return section + 1;
    return QVariant();
}

GridFilter::GridFilter(QObject *parent)
    : QSortFilterProxyModel(parent), m_column(-1), m_kind(StatusColors::None)
{
    setSortRole(GridModel::SortRole);
    setSortCaseSensitivity(Qt::CaseInsensitive);
    setSortLocaleAware(true);
    setDynamicSortFilter(true);
}

void GridFilter::setText(const QString &text)
{
    m_text = text.trimmed();
    invalidateFilter();
}

void GridFilter::setColumnValue(int column, const QString &value)
{
    m_column = column;
    m_value = value;
    invalidateFilter();
}

void GridFilter::setRowFilter(int kind)
{
    m_kind = kind;
    invalidateFilter();
}

bool GridFilter::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    Q_UNUSED(sourceParent);
    const GridModel *m = qobject_cast<const GridModel *>(sourceModel());
    if (!m)
        return true;
    const GridModel::Row &r = m->rowAt(sourceRow);
    if (m_column >= 0 && !m_value.isEmpty()) {
        const QString v = m_column < r.cells.size() ? r.cells.at(m_column).toString() : QString();
        if (v != m_value)
            return false;
    }
    if (m_kind != StatusColors::None && r.filterKind != m_kind)
        return false;
    if (m_text.isEmpty())
        return true;
    for (int c = 0; c < r.cells.size(); ++c)
        if (r.cells.at(c).toString().contains(m_text, Qt::CaseInsensitive))
            return true;
    return r.filterText.contains(m_text, Qt::CaseInsensitive);
}

bool GridFilter::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    const QVariant l = left.data(GridModel::SortRole);
    const QVariant r = right.data(GridModel::SortRole);
    const int lt = l.userType();
    if (lt == r.userType()) {
        switch (lt) {
        case QMetaType::Int:
        case QMetaType::LongLong:
        case QMetaType::Double:
            return l.toDouble() < r.toDouble();
        case QMetaType::QDateTime:
            return l.toDateTime() < r.toDateTime();
        case QMetaType::QDate:
            return l.toDate() < r.toDate();
        case QMetaType::QTime:
            return l.toTime() < r.toTime();
        default:
            break;
        }
    }
    if (!l.isValid() && r.isValid())
        return true;
    if (l.isValid() && !r.isValid())
        return false;
    return lessByName(l.toString(), r.toString());
}
