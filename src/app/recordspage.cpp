#include "recordspage.h"
#include "appcontext.h"
#include "gridmodel.h"
#include "periodselector.h"
#include "uiutil.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QTableView>
#include <QVBoxLayout>

namespace {
enum Col { ColDate, ColTime, ColName, ColTitle, ColDept, ColStatus, ColLate, ColIdentity, ColSource, ColExtra, ColCount };
}

RecordsPage::RecordsPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx)
{
    m_period = new PeriodSelector(true, this);
    m_period->setType(PeriodSelector::Week);

    m_dept = new QComboBox(this);
    m_dept->setMinimumContentsLength(14);
    m_dept->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLength);
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search name, title, department..."));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(220);
    m_showStatus = new QCheckBox(tr("Show calculated status"), this);
    m_showStatus->setToolTip(tr("Mark the first check-in of each person and day as Normal or Late "
                                "according to the check-in threshold"));
    m_showStatus->setChecked(m_ctx->settings()->value(QStringLiteral("ui/records/showStatus"), true).toBool());
    m_count = new QLabel(this);
    m_delete = new QPushButton(tr("Delete"), this);
    m_delete->setToolTip(tr("Delete the selected check-in records"));

    m_model = new GridModel(this);
    QStringList headers;
    headers << tr("Date") << tr("Time") << tr("Name") << tr("Title") << tr("Department") << tr("Status")
            << tr("Late (min)") << tr("Identity") << tr("Source file") << tr("Other columns");
    m_model->setHeaders(headers);
    m_model->setAlignment(ColLate, Qt::AlignRight | Qt::AlignVCenter);
    m_model->setAlignment(ColStatus, Qt::AlignCenter);
    m_filter = new GridFilter(this);
    m_filter->setSourceModel(m_model);

    m_view = UiUtil::makeTable(this);
    m_view->setModel(m_filter);
    m_view->sortByColumn(ColDate, Qt::AscendingOrder);
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    QHeaderView *h = m_view->horizontalHeader();
    h->resizeSection(ColDate, 130);
    h->resizeSection(ColTime, 80);
    h->resizeSection(ColName, 150);
    h->resizeSection(ColTitle, 140);
    h->resizeSection(ColDept, 140);
    h->resizeSection(ColStatus, 80);
    h->resizeSection(ColLate, 80);
    h->resizeSection(ColIdentity, 110);
    h->resizeSection(ColSource, 160);

    QHBoxLayout *top = new QHBoxLayout;
    top->addWidget(m_period);
    top->addStretch();

    QHBoxLayout *filters = new QHBoxLayout;
    filters->addWidget(new QLabel(tr("Department:"), this));
    filters->addWidget(m_dept);
    filters->addWidget(m_search, 1);
    filters->addSpacing(12);
    filters->addWidget(m_showStatus);
    filters->addStretch();
    filters->addWidget(m_count);
    filters->addSpacing(12);
    filters->addWidget(m_delete);

    QVBoxLayout *l = new QVBoxLayout(this);
    l->addLayout(top);
    l->addLayout(filters);
    l->addWidget(m_view, 1);

    connect(m_period, SIGNAL(changed()), this, SLOT(reload()));
    connect(m_dept, SIGNAL(currentIndexChanged(int)), this, SLOT(applyFilter()));
    connect(m_search, SIGNAL(textChanged(QString)), this, SLOT(applyFilter()));
    connect(m_showStatus, SIGNAL(toggled(bool)), this, SLOT(reload()));
    connect(m_delete, SIGNAL(clicked()), this, SLOT(deleteSelected()));
    connect(m_view, SIGNAL(customContextMenuRequested(QPoint)), this, SLOT(contextMenu(QPoint)));
    connect(m_view->selectionModel(), SIGNAL(selectionChanged(QItemSelection, QItemSelection)), this,
            SLOT(updateButtons()));
    connect(ctx, SIGNAL(dataChanged()), this, SLOT(reload()));
    connect(ctx, SIGNAL(settingsChanged()), this, SLOT(reload()));

    reload();
}

void RecordsPage::showRange(const QDate &from, const QDate &to)
{
    m_period->setRange(from, to);
}

bool RecordsPage::statusShown() const
{
    return m_showStatus->isChecked();
}

void RecordsPage::reload()
{
    m_ctx->settings()->setValue(QStringLiteral("ui/records/showStatus"), m_showStatus->isChecked());
    UiUtil::fillDepartments(m_dept, m_ctx->db()->departments());
    m_rows = m_ctx->db()->checkins(m_period->from(), m_period->to());
    const AttendanceRules rules = m_ctx->rules();
    QVector<int> late;
    const QVector<DayStatus> st = Attendance::recordStatuses(m_rows, rules, &late);
    const bool withStatus = m_showStatus->isChecked();

    QVector<GridModel::Row> rows;
    rows.reserve(m_rows.size());
    bool identityDiffers = false;
    for (int i = 0; i < m_rows.size(); ++i) {
        const CheckinRow &c = m_rows.at(i);
        if (c.key != c.name)
            identityDiffers = true;
        GridModel::Row r;
        r.cells.resize(ColCount);
        r.sortKeys.resize(ColCount);
        r.cells[ColDate] = QLocale().toString(c.timestamp.date(), QStringLiteral("yyyy-MM-dd ddd"));
        r.sortKeys[ColDate] = c.timestamp;
        r.cells[ColTime] = c.timestamp.time().toString(QStringLiteral("HH:mm:ss"));
        r.sortKeys[ColTime] = c.timestamp.time();
        r.cells[ColName] = c.name;
        r.cells[ColTitle] = c.title;
        r.cells[ColDept] = c.department;
        if (st.at(i) == DayStatus::None) {
            r.cells[ColStatus] = tr("Repeat");
        } else {
            r.cells[ColStatus] = dayStatusText(st.at(i));
        }
        r.sortKeys[ColStatus] = int(st.at(i));
        if (late.at(i) > 0)
            r.cells[ColLate] = late.at(i);
        r.sortKeys[ColLate] = late.at(i);
        r.cells[ColIdentity] = c.key;
        r.cells[ColSource] = c.source;
        if (!c.extraJson.isEmpty()) {
            const QJsonObject o = QJsonDocument::fromJson(c.extraJson.toUtf8()).object();
            QStringList parts;
            for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it)
                parts << it.key() + QStringLiteral(": ") + it.value().toString();
            r.cells[ColExtra] = parts.join(QStringLiteral("; "));
        }
        if (withStatus) {
            r.kinds = QVector<int>(ColCount, StatusColors::None);
            const int kind = st.at(i) == DayStatus::Normal ? StatusColors::Normal
                           : st.at(i) == DayStatus::Late ? StatusColors::Late : StatusColors::Repeat;
            r.kinds[ColStatus] = kind;
            if (kind == StatusColors::Late)
                r.kinds[ColLate] = kind;
            if (kind == StatusColors::Repeat)
                r.rowKind = StatusColors::Repeat;
        }
        r.payload = c.id;
        rows.append(r);
    }
    m_model->setRows(rows);
    m_view->setColumnHidden(ColIdentity, !identityDiffers);
    updateColumns();
    applyFilter();
}

void RecordsPage::updateColumns()
{
    const bool withStatus = m_showStatus->isChecked();
    m_view->setColumnHidden(ColStatus, !withStatus);
    m_view->setColumnHidden(ColLate, !withStatus);
}

void RecordsPage::applyFilter()
{
    m_filter->setColumnValue(ColDept, UiUtil::selectedDepartment(m_dept));
    m_filter->setText(m_search->text());
    const int shown = m_filter->rowCount();
    if (shown == m_rows.size())
        m_count->setText(tr("%n check-in(s)", 0, shown));
    else
        m_count->setText(tr("%1 of %n check-in(s)", 0, m_rows.size()).arg(shown));
    updateButtons();
}

void RecordsPage::updateButtons()
{
    m_delete->setEnabled(m_view->selectionModel() && m_view->selectionModel()->hasSelection());
}

QVector<CheckinRow> RecordsPage::visibleRecords() const
{
    QHash<qint64, int> byId;
    for (int i = 0; i < m_rows.size(); ++i)
        byId.insert(m_rows.at(i).id, i);
    QVector<CheckinRow> out;
    for (int r = 0; r < m_filter->rowCount(); ++r) {
        const qint64 id = m_filter->index(r, 0).data(GridModel::PayloadRole).toLongLong();
        out.append(m_rows.at(byId.value(id)));
    }
    return out;
}

void RecordsPage::deleteSelected()
{
    const QModelIndexList sel = m_view->selectionModel()->selectedRows();
    if (sel.isEmpty())
        return;
    if (QMessageBox::question(this, tr("Delete check-ins"),
                              tr("Delete %n selected check-in record(s)? This cannot be undone.", 0, sel.size()),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    QList<qint64> ids;
    for (int i = 0; i < sel.size(); ++i)
        ids << sel.at(i).data(GridModel::PayloadRole).toLongLong();
    if (!m_ctx->db()->deleteCheckins(ids))
        QMessageBox::warning(this, tr("Delete check-ins"), m_ctx->db()->lastError());
    m_ctx->notifyDataChanged();
}

void RecordsPage::contextMenu(const QPoint &pos)
{
    QMenu menu(this);
    QAction *copy = menu.addAction(tr("Copy"));
    copy->setShortcut(QKeySequence::Copy);
    QAction *del = menu.addAction(tr("Delete..."));
    const bool has = m_view->selectionModel()->hasSelection();
    copy->setEnabled(has);
    del->setEnabled(has);
    QAction *chosen = menu.exec(m_view->viewport()->mapToGlobal(pos));
    if (chosen == copy)
        UiUtil::copySelection(m_view);
    else if (chosen == del)
        deleteSelected();
}
