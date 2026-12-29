#include "summarypage.h"
#include "absencedialog.h"
#include "appcontext.h"
#include "gridmodel.h"
#include "periodselector.h"
#include "reasons.h"
#include "reportbuilder.h"
#include "uiutil.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableView>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
const int kFixedCols = 3; // name, title, department

int cellKind(const DayCell &c)
{
    switch (c.status) {
    case DayStatus::Normal: return c.offDay ? StatusColors::OffDay : StatusColors::Normal;
    case DayStatus::Late: return StatusColors::Late;
    case DayStatus::Absent: return c.reason.isEmpty() ? StatusColors::Absent : StatusColors::Excused;
    case DayStatus::OffDay: return StatusColors::OffDay;
    case DayStatus::Pending: return StatusColors::Pending;
    default: return StatusColors::None;
    }
}
}

SummaryPage::SummaryPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx)
{
    m_period = new PeriodSelector(false, this);
    m_period->setType(PeriodSelector::Month);

    m_dept = new QComboBox(this);
    m_dept->setMinimumContentsLength(14);
    m_dept->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLength);
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search..."));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(200);

    QToolButton *summaryBtn = new QToolButton(this);
    summaryBtn->setText(tr("Summary"));
    summaryBtn->setCheckable(true);
    summaryBtn->setChecked(true);
    summaryBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    QToolButton *detailBtn = new QToolButton(this);
    detailBtn->setText(tr("Daily detail"));
    detailBtn->setCheckable(true);
    detailBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_viewGroup = new QButtonGroup(this);
    m_viewGroup->setExclusive(true);
    m_viewGroup->addButton(summaryBtn, 0);
    m_viewGroup->addButton(detailBtn, 1);

    QPushButton *exportBtn = new QPushButton(tr("Export to Excel..."), this);
    exportBtn->setToolTip(tr("Save this period's statistics as an Excel workbook"));

    m_info = new QLabel(this);
    m_info->setWordWrap(true);

    m_summary = new GridModel(this);
    m_detail = new GridModel(this);
    m_summaryFilter = new GridFilter(this);
    m_summaryFilter->setSourceModel(m_summary);
    m_detailFilter = new GridFilter(this);
    m_detailFilter->setSourceModel(m_detail);

    m_summaryView = UiUtil::makeTable(this);
    m_summaryView->setModel(m_summaryFilter);
    m_summaryView->sortByColumn(0, Qt::AscendingOrder);
    m_detailView = UiUtil::makeTable(this);
    m_detailView->setModel(m_detailFilter);
    m_detailView->sortByColumn(0, Qt::AscendingOrder);
    m_detailView->setSelectionBehavior(QAbstractItemView::SelectItems);
    m_detailView->horizontalHeader()->setStretchLastSection(false);
    m_detailView->setToolTip(tr("Double-click an absence to record its reason"));

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(m_summaryView);
    m_stack->addWidget(m_detailView);

    QHBoxLayout *top = new QHBoxLayout;
    top->addWidget(m_period);
    top->addStretch();
    top->addWidget(exportBtn);

    QHBoxLayout *filters = new QHBoxLayout;
    filters->addWidget(new QLabel(tr("Department:"), this));
    filters->addWidget(m_dept);
    filters->addWidget(m_search, 1);
    filters->addStretch();
    filters->addWidget(new QLabel(tr("View:"), this));
    filters->addWidget(summaryBtn);
    filters->addWidget(detailBtn);

    QVBoxLayout *l = new QVBoxLayout(this);
    l->addLayout(top);
    l->addLayout(filters);
    l->addWidget(m_info);
    l->addWidget(m_stack, 1);

    connect(m_period, SIGNAL(changed()), this, SLOT(reload()));
    connect(m_dept, SIGNAL(currentIndexChanged(int)), this, SLOT(applyFilter()));
    connect(m_search, SIGNAL(textChanged(QString)), this, SLOT(applyFilter()));
    connect(m_viewGroup, SIGNAL(buttonClicked(int)), this, SLOT(switchView(int)));
    connect(exportBtn, SIGNAL(clicked()), this, SIGNAL(exportRequested()));
    connect(m_detailView, SIGNAL(activated(QModelIndex)), this, SLOT(detailActivated(QModelIndex)));
    connect(ctx, SIGNAL(dataChanged()), this, SLOT(reload()));
    connect(ctx, SIGNAL(settingsChanged()), this, SLOT(reload()));
    reload();
}

QString SummaryPage::department() const
{
    return UiUtil::selectedDepartment(m_dept);
}

void SummaryPage::switchView(int id)
{
    m_stack->setCurrentIndex(id);
}

void SummaryPage::reload()
{
    UiUtil::fillDepartments(m_dept, m_ctx->db()->departments());
    const QDate from = m_period->from();
    const QDate to = m_period->to();
    const AttendanceRules rules = m_ctx->rules();
    m_report = Attendance::compute(m_ctx->db()->employees(), m_ctx->db()->checkins(from, to),
                                   m_ctx->db()->absences(from, to), from, to, rules, QDateTime::currentDateTime(),
                                   m_ctx->reasonCodes());

    QString ruleText = tr("Threshold %1").arg(rules.threshold.toString(QStringLiteral("HH:mm")));
    if (rules.graceMinutes > 0)
        ruleText += QLatin1Char(' ') + tr("+ %n min grace", 0, rules.graceMinutes);
    m_info->setText(tr("%n working day(s)", 0, m_report.workingDays) + QStringLiteral("  |  ") + ruleText);

    // --- summary
    QStringList h;
    h << tr("Name") << tr("Title") << tr("Department") << tr("Working days") << tr("Present") << tr("Normal")
      << tr("Late") << tr("Late (min)") << tr("Absent");
    for (int i = 0; i < m_report.reasonsUsed.size(); ++i)
        h << Reasons::display(m_report.reasonsUsed.at(i));
    h << tr("No reason") << tr("Day-off check-ins") << tr("Attendance");
    QStringList tips;
    tips << QString() << QString() << QString() << tr("Working days the person was expected (up to today)")
         << tr("Working days with a check-in") << tr("Checked in on time") << tr("Checked in after the threshold")
         << tr("Total minutes late") << tr("Working days without a check-in");
    for (int i = 0; i < m_report.reasonsUsed.size(); ++i)
        tips << tr("Absences with reason \"%1\"").arg(Reasons::display(m_report.reasonsUsed.at(i)));
    tips << tr("Absences without a recorded reason") << tr("Check-ins on non-working days")
         << tr("Present / working days");
    m_summary->setHeaders(h);
    m_summary->setToolTips(tips);
    for (int c = 3; c < h.size(); ++c)
        m_summary->setAlignment(c, Qt::AlignRight | Qt::AlignVCenter);

    QVector<GridModel::Row> rows;
    for (int i = 0; i < m_report.people.size(); ++i) {
        const PersonSummary &p = m_report.people.at(i);
        GridModel::Row r;
        r.kinds = QVector<int>(h.size(), StatusColors::None);
        r.cells << p.person.name << p.person.title << p.person.department << p.workdays << p.present << p.normal
                << p.late << p.lateMinutes << p.absent;
        r.sortKeys = QVector<QVariant>(h.size());
        if (p.late > 0) {
            r.kinds[6] = StatusColors::Late;
            r.kinds[7] = StatusColors::Late;
        }
        if (p.absent > 0)
            r.kinds[8] = StatusColors::Absent;
        for (int k = 0; k < m_report.reasonsUsed.size(); ++k) {
            const int n = p.absentByReason.value(m_report.reasonsUsed.at(k));
            r.cells << n;
            if (n > 0)
                r.kinds[r.cells.size() - 1] = StatusColors::Excused;
        }
        r.cells << p.unspecified << p.offDayCheckins;
        if (p.unspecified > 0)
            r.kinds[r.cells.size() - 2] = StatusColors::Absent;
        if (p.workdays > 0) {
            r.cells << QVariant(QString(QString::number(p.attendanceRate() * 100.0, 'f', 1) + QLatin1Char('%')));
            r.sortKeys[r.cells.size() - 1] = p.attendanceRate();
        } else {
            r.cells << QString();
            r.sortKeys[r.cells.size() - 1] = -1.0;
        }
        if (!p.registered)
            r.kinds[0] = StatusColors::Unregistered;
        r.payload = p.person.key;
        rows.append(r);
    }
    m_summary->setRows(rows);
    m_summaryView->resizeColumnsToContents();
    for (int c = 0; c < h.size(); ++c) {
        const int w = m_summaryView->horizontalHeader()->sectionSize(c);
        m_summaryView->horizontalHeader()->resizeSection(c, qBound(c < 3 ? 120 : 70, w + 12, 260));
    }

    // --- daily detail
    QStringList dh;
    dh << tr("Name") << tr("Title") << tr("Department");
    for (int d = 0; d < m_report.dates.size(); ++d)
        dh << m_report.dates.at(d).toString(QStringLiteral("MM-dd")) + QLatin1Char(' ')
                        + QLocale().toString(m_report.dates.at(d), QStringLiteral("ddd"));
    m_detail->setHeaders(dh);
    for (int c = kFixedCols; c < dh.size(); ++c)
        m_detail->setAlignment(c, Qt::AlignCenter);
    QVector<GridModel::Row> drows;
    for (int i = 0; i < m_report.people.size(); ++i) {
        const PersonSummary &p = m_report.people.at(i);
        GridModel::Row r;
        r.cells << p.person.name << p.person.title << p.person.department;
        r.kinds = QVector<int>(dh.size(), StatusColors::None);
        r.sortKeys = QVector<QVariant>(dh.size());
        for (int d = 0; d < p.days.size(); ++d) {
            const DayCell &c = p.days.at(d);
            QString text = ReportBuilder::dayCellText(c);
            if (c.status == DayStatus::Late)
                text = c.first.toString(QStringLiteral("HH:mm")) + QStringLiteral(" +") + QString::number(c.lateMinutes);
            r.cells << text;
            r.kinds[kFixedCols + d] = cellKind(c);
            r.sortKeys[kFixedCols + d] = int(c.status) * 10000 + (c.first.isValid() ? QTime(0, 0).secsTo(c.first) / 60 : 0);
        }
        if (!p.registered)
            r.kinds[0] = StatusColors::Unregistered;
        r.payload = p.person.key;
        drows.append(r);
    }
    m_detail->setRows(drows);
    m_detailView->horizontalHeader()->resizeSection(0, 150);
    m_detailView->horizontalHeader()->resizeSection(1, 120);
    m_detailView->horizontalHeader()->resizeSection(2, 120);
    for (int c = kFixedCols; c < dh.size(); ++c)
        m_detailView->horizontalHeader()->resizeSection(c, m_report.dates.size() > 7 ? 82 : 110);
    applyFilter();
}

void SummaryPage::applyFilter()
{
    const QString dept = UiUtil::selectedDepartment(m_dept);
    m_summaryFilter->setColumnValue(2, dept);
    m_summaryFilter->setText(m_search->text());
    m_detailFilter->setColumnValue(2, dept);
    m_detailFilter->setText(m_search->text());
}

void SummaryPage::detailActivated(const QModelIndex &index)
{
    const QModelIndex src = m_detailFilter->mapToSource(index);
    const int dayIdx = src.column() - kFixedCols;
    if (dayIdx < 0 || dayIdx >= m_report.dates.size())
        return;
    const QString key = m_detail->rowAt(src.row()).payload.toString();
    const PersonSummary *person = 0;
    for (int i = 0; i < m_report.people.size(); ++i)
        if (m_report.people.at(i).person.key == key)
            person = &m_report.people.at(i);
    if (!person)
        return;
    const DayCell &cell = person->days.at(dayIdx);
    if (cell.status != DayStatus::Absent)
        return;
    const QDate d = m_report.dates.at(dayIdx);
    AbsenceDialog dlg(m_ctx->reasonCodes(), person->person.name, d, this);
    Absence a;
    a.reason = cell.reason;
    a.note = cell.note;
    dlg.setAbsence(a);
    if (dlg.exec() != QDialog::Accepted)
        return;
    const bool ok = dlg.clearRequested() ? m_ctx->db()->clearAbsence(key, d) : m_ctx->db()->setAbsence(key, d, dlg.absence());
    if (!ok)
        QMessageBox::warning(this, tr("Absence reason"), m_ctx->db()->lastError());
    m_ctx->notifyDataChanged();
}
