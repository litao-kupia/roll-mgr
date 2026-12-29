#include "attendancepage.h"
#include "absencedialog.h"
#include "appcontext.h"
#include "gridmodel.h"
#include "reasons.h"
#include "uiutil.h"

#include <QComboBox>
#include <QDateEdit>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QTableView>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
enum Col { ColName, ColTitle, ColDept, ColStatus, ColFirst, ColLast, ColCount, ColLate, ColReason, ColNote, NCols };

int kindFor(const DayCell &c)
{
    switch (c.status) {
    case DayStatus::Normal: return StatusColors::Normal;
    case DayStatus::Late: return StatusColors::Late;
    case DayStatus::Absent: return c.reason.isEmpty() ? StatusColors::Absent : StatusColors::Excused;
    case DayStatus::Pending: return StatusColors::Pending;
    case DayStatus::OffDay: return StatusColors::OffDay;
    default: return StatusColors::None;
    }
}
}

AttendancePage::AttendancePage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx)
{
    QToolButton *prev = new QToolButton(this);
    prev->setArrowType(Qt::LeftArrow);
    prev->setAutoRaise(true);
    prev->setToolTip(tr("Previous day"));
    QToolButton *next = new QToolButton(this);
    next->setArrowType(Qt::RightArrow);
    next->setAutoRaise(true);
    next->setToolTip(tr("Next day"));
    m_date = new QDateEdit(QDate::currentDate(), this);
    m_date->setCalendarPopup(true);
    m_date->setDisplayFormat(QStringLiteral("yyyy-MM-dd ddd"));
    QToolButton *todayBtn = new QToolButton(this);
    todayBtn->setText(tr("Today"));
    m_dayInfo = new QLabel(this);
    QFont f = m_dayInfo->font();
    f.setBold(true);
    m_dayInfo->setFont(f);

    m_chipExpected = UiUtil::makeChip(this);
    m_chipNormal = UiUtil::makeChip(this);
    m_chipLate = UiUtil::makeChip(this);
    m_chipAbsent = UiUtil::makeChip(this);
    m_chipExcused = UiUtil::makeChip(this);
    m_chipPending = UiUtil::makeChip(this);

    m_dept = new QComboBox(this);
    m_dept->setMinimumContentsLength(14);
    m_dept->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLength);
    m_statusFilter = new QComboBox(this);
    m_statusFilter->addItem(tr("All statuses"), int(StatusColors::None));
    m_statusFilter->addItem(tr("Normal"), int(StatusColors::Normal));
    m_statusFilter->addItem(tr("Late"), int(StatusColors::Late));
    m_statusFilter->addItem(tr("Absent (no reason)"), int(StatusColors::Absent));
    m_statusFilter->addItem(tr("Absent (with reason)"), int(StatusColors::Excused));
    m_statusFilter->addItem(tr("Not yet checked in"), int(StatusColors::Pending));
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search..."));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(200);

    m_setReason = new QPushButton(tr("Set absence reason..."), this);
    m_setReason->setToolTip(tr("Record why the selected people did not check in (double-click a row also works)"));
    m_clearReason = new QPushButton(tr("Clear reason"), this);

    m_model = new GridModel(this);
    QStringList headers;
    headers << tr("Name") << tr("Title") << tr("Department") << tr("Status") << tr("First check-in")
            << tr("Last check-in") << tr("Check-ins") << tr("Late (min)") << tr("Absence reason") << tr("Note");
    m_model->setHeaders(headers);
    m_model->setAlignment(ColStatus, Qt::AlignCenter);
    m_model->setAlignment(ColFirst, Qt::AlignCenter);
    m_model->setAlignment(ColLast, Qt::AlignCenter);
    m_model->setAlignment(ColCount, Qt::AlignRight | Qt::AlignVCenter);
    m_model->setAlignment(ColLate, Qt::AlignRight | Qt::AlignVCenter);
    m_filter = new GridFilter(this);
    m_filter->setSourceModel(m_model);
    m_view = UiUtil::makeTable(this);
    m_view->setModel(m_filter);
    m_view->sortByColumn(ColName, Qt::AscendingOrder);
    QHeaderView *h = m_view->horizontalHeader();
    h->resizeSection(ColName, 150);
    h->resizeSection(ColTitle, 140);
    h->resizeSection(ColDept, 140);
    h->resizeSection(ColStatus, 110);
    h->resizeSection(ColFirst, 100);
    h->resizeSection(ColLast, 100);
    h->resizeSection(ColCount, 80);
    h->resizeSection(ColLate, 80);
    h->resizeSection(ColReason, 130);

    QHBoxLayout *top = new QHBoxLayout;
    top->addWidget(prev);
    top->addWidget(m_date);
    top->addWidget(next);
    top->addWidget(todayBtn);
    top->addSpacing(12);
    top->addWidget(m_dayInfo);
    top->addStretch();

    QHBoxLayout *chips = new QHBoxLayout;
    chips->addWidget(m_chipExpected);
    chips->addWidget(m_chipNormal);
    chips->addWidget(m_chipLate);
    chips->addWidget(m_chipAbsent);
    chips->addWidget(m_chipExcused);
    chips->addWidget(m_chipPending);
    chips->addStretch();

    QHBoxLayout *filters = new QHBoxLayout;
    filters->addWidget(new QLabel(tr("Department:"), this));
    filters->addWidget(m_dept);
    filters->addWidget(new QLabel(tr("Status:"), this));
    filters->addWidget(m_statusFilter);
    filters->addWidget(m_search, 1);
    filters->addStretch();
    filters->addWidget(m_setReason);
    filters->addWidget(m_clearReason);

    QVBoxLayout *l = new QVBoxLayout(this);
    l->addLayout(top);
    l->addLayout(chips);
    l->addLayout(filters);
    l->addWidget(m_view, 1);

    connect(prev, SIGNAL(clicked()), this, SLOT(prevDay()));
    connect(next, SIGNAL(clicked()), this, SLOT(nextDay()));
    connect(todayBtn, SIGNAL(clicked()), this, SLOT(today()));
    connect(m_date, SIGNAL(dateChanged(QDate)), this, SLOT(reload()));
    connect(m_dept, SIGNAL(currentIndexChanged(int)), this, SLOT(applyFilter()));
    connect(m_statusFilter, SIGNAL(currentIndexChanged(int)), this, SLOT(applyFilter()));
    connect(m_search, SIGNAL(textChanged(QString)), this, SLOT(applyFilter()));
    connect(m_setReason, SIGNAL(clicked()), this, SLOT(setReason()));
    connect(m_clearReason, SIGNAL(clicked()), this, SLOT(clearReason()));
    connect(m_view, SIGNAL(activated(QModelIndex)), this, SLOT(activated(QModelIndex)));
    connect(m_view->selectionModel(), SIGNAL(selectionChanged(QItemSelection, QItemSelection)), this,
            SLOT(updateButtons()));
    connect(ctx, SIGNAL(dataChanged()), this, SLOT(reload()));
    connect(ctx, SIGNAL(settingsChanged()), this, SLOT(reload()));
    reload();
}

QDate AttendancePage::date() const
{
    return m_date->date();
}

void AttendancePage::setDate(const QDate &d)
{
    m_date->setDate(d);
}

void AttendancePage::prevDay()
{
    m_date->setDate(m_date->date().addDays(-1));
}

void AttendancePage::nextDay()
{
    m_date->setDate(m_date->date().addDays(1));
}

void AttendancePage::today()
{
    m_date->setDate(QDate::currentDate());
}

void AttendancePage::reload()
{
    const QDate d = m_date->date();
    UiUtil::fillDepartments(m_dept, m_ctx->db()->departments());
    const AttendanceRules rules = m_ctx->rules();
    const QMap<QDate, QString> holidays = m_ctx->db()->holidays();
    m_report = Attendance::compute(m_ctx->db()->employees(), m_ctx->db()->checkins(d, d), m_ctx->db()->absences(d, d), d,
                                   d, rules, QDateTime::currentDateTime(), m_ctx->reasonCodes());

    QString info;
    if (holidays.contains(d))
        info = tr("Holiday: %1").arg(holidays.value(d).isEmpty() ? tr("(no description)") : holidays.value(d));
    else if (!rules.isWorkday(d))
        info = tr("Non-working day");
    else
        info = tr("Working day, check-in by %1").arg(rules.threshold.addSecs(rules.graceMinutes * 60).toString(QStringLiteral("HH:mm")));
    if (d > QDate::currentDate())
        info += QStringLiteral("  ") + QChar(0x00B7) + QStringLiteral("  ") + tr("future date");
    m_dayInfo->setText(info);

    QVector<GridModel::Row> rows;
    int expected = 0, normal = 0, late = 0, absent = 0, excused = 0, pending = 0;
    for (int i = 0; i < m_report.people.size(); ++i) {
        const PersonSummary &p = m_report.people.at(i);
        const DayCell &c = p.days.at(0);
        if (c.status == DayStatus::None)
            continue;
        if (c.status == DayStatus::OffDay && !c.count)
            continue; // nobody is expected on a day off
        GridModel::Row r;
        r.cells.resize(NCols);
        r.sortKeys.resize(NCols);
        r.kinds = QVector<int>(NCols, StatusColors::None);
        r.cells[ColName] = p.person.name;
        if (!p.registered)
            r.cells[ColName] = QString(p.person.name + QLatin1Char(' ') + tr("(not in employee list)"));
        r.cells[ColTitle] = p.person.title;
        r.cells[ColDept] = p.person.department;
        QString status = dayStatusText(c.status);
        if (c.status == DayStatus::Normal && c.offDay)
            status = tr("Day-off check-in");
        if (c.status == DayStatus::Future)
            status = QString();
        r.cells[ColStatus] = status;
        r.sortKeys[ColStatus] = int(c.status);
        if (c.count > 0) {
            r.cells[ColFirst] = c.first.toString(QStringLiteral("HH:mm:ss"));
            r.sortKeys[ColFirst] = c.first;
            r.cells[ColLast] = c.count > 1 ? c.last.toString(QStringLiteral("HH:mm:ss")) : QString();
            r.sortKeys[ColLast] = c.last;
            r.cells[ColCount] = c.count;
        }
        if (c.lateMinutes > 0)
            r.cells[ColLate] = c.lateMinutes;
        r.sortKeys[ColLate] = c.lateMinutes;
        if (!c.reason.isEmpty())
            r.cells[ColReason] = Reasons::display(c.reason);
        r.cells[ColNote] = c.note;
        const int kind = kindFor(c);
        r.kinds[ColStatus] = kind;
        if (kind == StatusColors::Late)
            r.kinds[ColLate] = kind;
        if (kind == StatusColors::Excused)
            r.kinds[ColReason] = kind;
        if (!p.registered)
            r.kinds[ColName] = StatusColors::Unregistered;
        r.filterKind = kind;
        r.payload = p.person.key;

        switch (c.status) {
        case DayStatus::Normal: if (!c.offDay) { ++normal; ++expected; } break;
        case DayStatus::Late: ++late; ++expected; break;
        case DayStatus::Absent: ++expected; if (c.reason.isEmpty()) ++absent; else ++excused; break;
        case DayStatus::Pending: ++pending; ++expected; break;
        default: break;
        }
        rows.append(r);
    }
    m_model->setRows(rows);

    UiUtil::setChip(m_chipExpected, tr("Expected: %1").arg(expected), StatusColors::None);
    UiUtil::setChip(m_chipNormal, tr("Normal: %1").arg(normal), StatusColors::Normal);
    UiUtil::setChip(m_chipLate, tr("Late: %1").arg(late), StatusColors::Late);
    UiUtil::setChip(m_chipAbsent, tr("Absent: %1").arg(absent), StatusColors::Absent);
    UiUtil::setChip(m_chipExcused, tr("Absent with reason: %1").arg(excused), StatusColors::Excused);
    UiUtil::setChip(m_chipPending, tr("Not yet: %1").arg(pending), StatusColors::Pending);
    m_chipPending->setVisible(pending > 0);
    applyFilter();
}

void AttendancePage::applyFilter()
{
    m_filter->setColumnValue(ColDept, UiUtil::selectedDepartment(m_dept));
    m_filter->setRowFilter(m_statusFilter->itemData(m_statusFilter->currentIndex()).toInt());
    m_filter->setText(m_search->text());
    updateButtons();
}

QStringList AttendancePage::selectedAbsentKeys() const
{
    QStringList keys;
    const QModelIndexList sel = m_view->selectionModel()->selectedRows();
    for (int i = 0; i < sel.size(); ++i) {
        const QModelIndex src = m_filter->mapToSource(sel.at(i));
        const GridModel::Row &r = m_model->rowAt(src.row());
        if (r.filterKind == StatusColors::Absent || r.filterKind == StatusColors::Excused)
            keys << r.payload.toString();
    }
    return keys;
}

void AttendancePage::updateButtons()
{
    const QStringList keys = selectedAbsentKeys();
    m_setReason->setEnabled(!keys.isEmpty());
    bool anyReason = false;
    const QModelIndexList sel = m_view->selectionModel()->selectedRows();
    for (int i = 0; i < sel.size(); ++i)
        if (m_model->rowAt(m_filter->mapToSource(sel.at(i)).row()).filterKind == StatusColors::Excused)
            anyReason = true;
    m_clearReason->setEnabled(anyReason);
}

void AttendancePage::activated(const QModelIndex &index)
{
    Q_UNUSED(index);
    if (!selectedAbsentKeys().isEmpty())
        setReason();
}

void AttendancePage::setReason()
{
    const QStringList keys = selectedAbsentKeys();
    if (keys.isEmpty())
        return;
    const QDate d = m_date->date();
    QString who;
    Absence current;
    if (keys.size() == 1) {
        for (int i = 0; i < m_report.people.size(); ++i) {
            if (m_report.people.at(i).person.key == keys.first()) {
                who = m_report.people.at(i).person.name;
                current.reason = m_report.people.at(i).days.at(0).reason;
                current.note = m_report.people.at(i).days.at(0).note;
            }
        }
    } else {
        who = tr("%n people selected", 0, keys.size());
    }
    AbsenceDialog dlg(m_ctx->reasonCodes(), who, d, this);
    dlg.setAbsence(current);
    if (dlg.exec() != QDialog::Accepted)
        return;
    bool ok = true;
    for (int i = 0; i < keys.size(); ++i) {
        if (dlg.clearRequested())
            ok = m_ctx->db()->clearAbsence(keys.at(i), d) && ok;
        else
            ok = m_ctx->db()->setAbsence(keys.at(i), d, dlg.absence()) && ok;
    }
    if (!ok)
        QMessageBox::warning(this, tr("Absence reason"), m_ctx->db()->lastError());
    m_ctx->notifyDataChanged();
}

void AttendancePage::clearReason()
{
    const QModelIndexList sel = m_view->selectionModel()->selectedRows();
    for (int i = 0; i < sel.size(); ++i) {
        const GridModel::Row &r = m_model->rowAt(m_filter->mapToSource(sel.at(i)).row());
        if (r.filterKind == StatusColors::Excused)
            m_ctx->db()->clearAbsence(r.payload.toString(), m_date->date());
    }
    m_ctx->notifyDataChanged();
}
