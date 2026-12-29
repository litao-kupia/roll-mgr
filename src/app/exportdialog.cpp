#include "exportdialog.h"
#include "appcontext.h"
#include "periodselector.h"
#include "reportbuilder.h"
#include "uiutil.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

ExportDialog::ExportDialog(AppContext *ctx, QWidget *parent) : QDialog(parent), m_ctx(ctx)
{
    setWindowTitle(tr("Export attendance report"));
    m_period = new PeriodSelector(false, this);
    m_period->setType(PeriodSelector::Month);
    m_dept = new QComboBox(this);
    UiUtil::fillDepartments(m_dept, ctx->db()->departments());

    m_xlsx = new QRadioButton(tr("Excel workbook (.xlsx)"), this);
    m_csv = new QRadioButton(tr("CSV file (.csv)"), this);
    m_xlsx->setChecked(m_ctx->settings()->value(QStringLiteral("export/format"), QStringLiteral("xlsx")).toString()
                       != QLatin1String("csv"));
    m_csv->setChecked(!m_xlsx->isChecked());

    m_detail = new QCheckBox(tr("Daily detail sheet (status of every person on every day)"), this);
    m_detail->setChecked(m_ctx->settings()->value(QStringLiteral("export/detail"), true).toBool());
    m_records = new QCheckBox(tr("Check-in records sheet (every check-in with its status)"), this);
    m_records->setChecked(m_ctx->settings()->value(QStringLiteral("export/records"), true).toBool());
    m_csvTable = new QComboBox(this);
    m_csvTable->addItem(tr("Summary per person"), int(ReportBuilder::SummaryTable));
    m_csvTable->addItem(tr("Daily detail"), int(ReportBuilder::DetailTable));
    m_csvTable->addItem(tr("Check-in records"), int(ReportBuilder::RecordsTable));
    m_open = new QCheckBox(tr("Open the file after saving"), this);
    m_open->setChecked(m_ctx->settings()->value(QStringLiteral("export/open"), true).toBool());
    m_preview = new QLabel(this);
    m_preview->setWordWrap(true);
    m_preview->setStyleSheet(QStringLiteral("color: #666666;"));

    QGroupBox *what = new QGroupBox(tr("Period"), this);
    QFormLayout *wf = new QFormLayout(what);
    wf->addRow(tr("Period:"), m_period);
    wf->addRow(tr("Department:"), m_dept);
    wf->addRow(QString(), m_preview);

    QGroupBox *fmt = new QGroupBox(tr("Format"), this);
    QVBoxLayout *fl = new QVBoxLayout(fmt);
    fl->addWidget(m_xlsx);
    QHBoxLayout *xl = new QHBoxLayout;
    xl->addSpacing(24);
    QVBoxLayout *xopts = new QVBoxLayout;
    QLabel *always = new QLabel(tr("Summary sheet (always included, sorted by name)"), this);
    xopts->addWidget(always);
    xopts->addWidget(m_detail);
    xopts->addWidget(m_records);
    xl->addLayout(xopts);
    fl->addLayout(xl);
    fl->addWidget(m_csv);
    QHBoxLayout *cl = new QHBoxLayout;
    cl->addSpacing(24);
    cl->addWidget(new QLabel(tr("Table:"), this));
    cl->addWidget(m_csvTable);
    cl->addStretch();
    fl->addLayout(cl);

    QDialogButtonBox *bb = new QDialogButtonBox(this);
    bb->addButton(tr("Export..."), QDialogButtonBox::AcceptRole);
    bb->addButton(QDialogButtonBox::Cancel);
    connect(bb, SIGNAL(accepted()), this, SLOT(accept()));
    connect(bb, SIGNAL(rejected()), this, SLOT(reject()));

    QVBoxLayout *l = new QVBoxLayout(this);
    l->addWidget(what);
    l->addWidget(fmt);
    l->addWidget(m_open);
    l->addStretch();
    l->addWidget(bb);

    connect(m_period, SIGNAL(changed()), this, SLOT(updateUi()));
    connect(m_xlsx, SIGNAL(toggled(bool)), this, SLOT(updateUi()));
    connect(m_dept, SIGNAL(currentIndexChanged(int)), this, SLOT(updateUi()));
    updateUi();
}

void ExportDialog::setPeriod(int periodType, const QDate &anchor, const QDate &from, const QDate &to)
{
    if (periodType == PeriodSelector::Custom) {
        m_period->setRange(from, to);
        if (from == to)
            m_period->setType(PeriodSelector::Day);
    } else {
        m_period->setType(PeriodSelector::Type(periodType));
        m_period->setAnchor(anchor);
    }
}

void ExportDialog::setDepartment(const QString &dept)
{
    const int idx = m_dept->findData(dept);
    if (idx >= 0)
        m_dept->setCurrentIndex(idx);
}

void ExportDialog::updateUi()
{
    const bool x = m_xlsx->isChecked();
    m_detail->setEnabled(x);
    m_records->setEnabled(x);
    m_csvTable->setEnabled(!x);
    const AttendanceRules rules = m_ctx->rules();
    int working = 0;
    for (QDate d = m_period->from(); d <= m_period->to(); d = d.addDays(1))
        if (rules.isWorkday(d))
            ++working;
    m_preview->setText(tr("%n working day(s)", 0, working));
}

QString ExportDialog::defaultFileName() const
{
    QString name = tr("attendance");
    const QDate f = m_period->from();
    const QDate t = m_period->to();
    switch (m_period->type()) {
    case PeriodSelector::Month:
        name += f.toString(QStringLiteral("_yyyy-MM"));
        break;
    case PeriodSelector::Week:
        name += QStringLiteral("_%1-W%2").arg(f.year()).arg(f.weekNumber(), 2, 10, QLatin1Char('0'));
        break;
    case PeriodSelector::Today:
    case PeriodSelector::Day:
        name += f.toString(QStringLiteral("_yyyy-MM-dd"));
        break;
    default:
        name += f.toString(QStringLiteral("_yyyy-MM-dd")) + t.toString(QStringLiteral("_yyyy-MM-dd"));
        break;
    }
    const QString dept = UiUtil::selectedDepartment(m_dept);
    if (!dept.isEmpty()) {
        QString safe = dept;
        safe.replace(QRegExp(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("_"));
        name += QLatin1Char('_') + safe;
    }
    return name + (m_xlsx->isChecked() ? QStringLiteral(".xlsx") : QStringLiteral(".csv"));
}

void ExportDialog::accept()
{
    const bool x = m_xlsx->isChecked();
    QString dir = m_ctx->settings()->lastDirectory(QStringLiteral("export"));
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString filter = x ? tr("Excel workbook (*.xlsx)") : tr("CSV file (*.csv)");
    QString path = QFileDialog::getSaveFileName(this, tr("Save report"), QDir(dir).filePath(defaultFileName()), filter);
    if (path.isEmpty())
        return;
    const QString ext = x ? QStringLiteral(".xlsx") : QStringLiteral(".csv");
    if (!path.endsWith(ext, Qt::CaseInsensitive))
        path += ext;
    m_ctx->settings()->setLastDirectory(QStringLiteral("export"), QFileInfo(path).absolutePath());
    m_ctx->settings()->setValue(QStringLiteral("export/format"), x ? QStringLiteral("xlsx") : QStringLiteral("csv"));
    m_ctx->settings()->setValue(QStringLiteral("export/detail"), m_detail->isChecked());
    m_ctx->settings()->setValue(QStringLiteral("export/records"), m_records->isChecked());
    m_ctx->settings()->setValue(QStringLiteral("export/open"), m_open->isChecked());

    QApplication::setOverrideCursor(Qt::WaitCursor);
    const QDate from = m_period->from();
    const QDate to = m_period->to();
    const QString dept = UiUtil::selectedDepartment(m_dept);
    const AttendanceRules rules = m_ctx->rules();
    QVector<CheckinRow> records = m_ctx->db()->checkins(from, to);
    QVector<Employee> employees = m_ctx->db()->employees();
    if (!dept.isEmpty()) {
        QVector<CheckinRow> r2;
        for (int i = 0; i < records.size(); ++i)
            if (records.at(i).department == dept)
                r2.append(records.at(i));
        records = r2;
        QVector<Employee> e2;
        for (int i = 0; i < employees.size(); ++i)
            if (employees.at(i).department == dept)
                e2.append(employees.at(i));
        employees = e2;
    }
    PeriodReport rep = Attendance::compute(employees, records, m_ctx->db()->absences(from, to), from, to, rules,
                                           QDateTime::currentDateTime(), m_ctx->reasonCodes());
    if (!dept.isEmpty()) {
        QVector<PersonSummary> kept;
        for (int i = 0; i < rep.people.size(); ++i)
            if (rep.people.at(i).person.department == dept)
                kept.append(rep.people.at(i));
        rep.people = kept;
    }

    QString error;
    bool ok;
    if (x) {
        ReportOptions opt;
        opt.title = tr("Attendance report") + QStringLiteral(" - ") + m_period->describe();
        opt.departmentLabel = dept.isEmpty() ? tr("All departments") : tr("Department: %1").arg(dept);
        opt.includeDetail = m_detail->isChecked();
        opt.includeRecords = m_records->isChecked();
        ok = ReportBuilder::writeXlsx(path, rep, records, rules, opt, &error);
    } else {
        const ReportBuilder::Table t = ReportBuilder::Table(m_csvTable->itemData(m_csvTable->currentIndex()).toInt());
        ok = ReportBuilder::writeCsv(path, t, rep, records, rules, &error);
    }
    QApplication::restoreOverrideCursor();
    if (!ok) {
        QMessageBox::critical(this, tr("Export failed"), error);
        return;
    }
    if (m_open->isChecked())
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    else
        QMessageBox::information(this, tr("Export finished"), tr("The report was saved to:\n%1").arg(QDir::toNativeSeparators(path)));
    QDialog::accept();
}
