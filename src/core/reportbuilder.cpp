#include "reportbuilder.h"
#include "csvwriter.h"
#include "reasons.h"
#include "xlsxwriter.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>

namespace ReportBuilder {

namespace {

QString timeText(const QTime &t)
{
    return t.isValid() ? t.toString(QStringLiteral("HH:mm")) : QString();
}

QString dayHeader(const QDate &d)
{
    return d.toString(QStringLiteral("MM-dd")) + QLatin1Char('\n') + QLocale().toString(d, QStringLiteral("ddd"));
}

QStringList summaryHeader(const PeriodReport &rep)
{
    QStringList h;
    h << QCoreApplication::translate("ReportBuilder", "No.") << QCoreApplication::translate("ReportBuilder", "Name") << QCoreApplication::translate("ReportBuilder", "Title") << QCoreApplication::translate("ReportBuilder", "Department") << QCoreApplication::translate("ReportBuilder", "Working days") << QCoreApplication::translate("ReportBuilder", "Present")
      << QCoreApplication::translate("ReportBuilder", "Normal") << QCoreApplication::translate("ReportBuilder", "Late") << QCoreApplication::translate("ReportBuilder", "Late minutes") << QCoreApplication::translate("ReportBuilder", "Absent");
    for (int i = 0; i < rep.reasonsUsed.size(); ++i)
        h << QCoreApplication::translate("ReportBuilder", "Absent: %1").arg(Reasons::display(rep.reasonsUsed.at(i)));
    h << QCoreApplication::translate("ReportBuilder", "No reason") << QCoreApplication::translate("ReportBuilder", "Day-off check-ins") << QCoreApplication::translate("ReportBuilder", "Attendance rate");
    return h;
}

QString statusText(DayStatus s)
{
    return dayStatusText(s);
}

QString extraText(const QString &json)
{
    if (json.isEmpty())
        return QString();
    const QJsonObject o = QJsonDocument::fromJson(json.toUtf8()).object();
    QStringList parts;
    for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it)
        parts << it.key() + QStringLiteral(": ") + it.value().toString();
    return parts.join(QStringLiteral("; "));
}

} // namespace

QString dayCellText(const DayCell &cell)
{
    switch (cell.status) {
    case DayStatus::Normal:
        return timeText(cell.first);
    case DayStatus::Late:
        return timeText(cell.first) + QStringLiteral(" (") + QCoreApplication::translate("ReportBuilder", "Late") + QLatin1Char(')');
    case DayStatus::Absent:
        return cell.reason.isEmpty() ? QCoreApplication::translate("ReportBuilder", "Absent") : Reasons::display(cell.reason);
    case DayStatus::OffDay:
        return QStringLiteral("-");
    case DayStatus::Pending:
        return QCoreApplication::translate("ReportBuilder", "Not yet");
    default:
        return QString();
    }
}

QList<QStringList> tableRows(Table table, const PeriodReport &rep, const QVector<CheckinRow> &records,
                             const AttendanceRules &rules)
{
    QList<QStringList> rows;
    if (table == SummaryTable) {
        rows << summaryHeader(rep);
        for (int i = 0; i < rep.people.size(); ++i) {
            const PersonSummary &p = rep.people.at(i);
            QStringList r;
            r << QString::number(i + 1) << p.person.name << p.person.title << p.person.department
              << QString::number(p.workdays) << QString::number(p.present) << QString::number(p.normal)
              << QString::number(p.late) << QString::number(p.lateMinutes) << QString::number(p.absent);
            for (int k = 0; k < rep.reasonsUsed.size(); ++k)
                r << QString::number(p.absentByReason.value(rep.reasonsUsed.at(k)));
            r << QString::number(p.unspecified) << QString::number(p.offDayCheckins)
              << (p.workdays > 0 ? QString::number(p.attendanceRate() * 100.0, 'f', 1) + QLatin1Char('%') : QString());
            rows << r;
        }
    } else if (table == DetailTable) {
        QStringList h;
        h << QCoreApplication::translate("ReportBuilder", "Name") << QCoreApplication::translate("ReportBuilder", "Title") << QCoreApplication::translate("ReportBuilder", "Department");
        for (int d = 0; d < rep.dates.size(); ++d)
            h << rep.dates.at(d).toString(QStringLiteral("yyyy-MM-dd"));
        rows << h;
        for (int i = 0; i < rep.people.size(); ++i) {
            const PersonSummary &p = rep.people.at(i);
            QStringList r;
            r << p.person.name << p.person.title << p.person.department;
            for (int d = 0; d < p.days.size(); ++d)
                r << dayCellText(p.days.at(d));
            rows << r;
        }
    } else {
        QVector<int> late;
        const QVector<DayStatus> st = Attendance::recordStatuses(records, rules, &late);
        rows << (QStringList() << QCoreApplication::translate("ReportBuilder", "Date") << QCoreApplication::translate("ReportBuilder", "Time") << QCoreApplication::translate("ReportBuilder", "Name") << QCoreApplication::translate("ReportBuilder", "Title") << QCoreApplication::translate("ReportBuilder", "Department")
                               << QCoreApplication::translate("ReportBuilder", "Status") << QCoreApplication::translate("ReportBuilder", "Late minutes") << QCoreApplication::translate("ReportBuilder", "Identity") << QCoreApplication::translate("ReportBuilder", "Source")
                               << QCoreApplication::translate("ReportBuilder", "Other columns"));
        for (int i = 0; i < records.size(); ++i) {
            const CheckinRow &c = records.at(i);
            rows << (QStringList() << c.timestamp.date().toString(QStringLiteral("yyyy-MM-dd"))
                                   << c.timestamp.time().toString(QStringLiteral("HH:mm:ss")) << c.name << c.title
                                   << c.department
                                   << (st.at(i) == DayStatus::None ? QCoreApplication::translate("ReportBuilder", "Repeat") : statusText(st.at(i)))
                                   << (late.at(i) > 0 ? QString::number(late.at(i)) : QString()) << c.key << c.source
                                   << extraText(c.extraJson));
        }
    }
    return rows;
}

static void writeRecordsSheet(XlsxWriter &w, int sh, const QVector<CheckinRow> &records, const AttendanceRules &rules,
                              bool withStatus, int startRow)
{
    QVector<int> late;
    const QVector<DayStatus> st = Attendance::recordStatuses(records, rules, &late);
    QStringList h;
    h << QCoreApplication::translate("ReportBuilder", "Date") << QCoreApplication::translate("ReportBuilder", "Time") << QCoreApplication::translate("ReportBuilder", "Name") << QCoreApplication::translate("ReportBuilder", "Title") << QCoreApplication::translate("ReportBuilder", "Department");
    if (withStatus)
        h << QCoreApplication::translate("ReportBuilder", "Status") << QCoreApplication::translate("ReportBuilder", "Late minutes");
    h << QCoreApplication::translate("ReportBuilder", "Identity") << QCoreApplication::translate("ReportBuilder", "Source") << QCoreApplication::translate("ReportBuilder", "Other columns");
    for (int c = 0; c < h.size(); ++c)
        w.setCell(sh, startRow, c, h.at(c), XlsxWriter::Header);
    for (int i = 0; i < records.size(); ++i) {
        const CheckinRow &r = records.at(i);
        const int row = startRow + 1 + i;
        int c = 0;
        w.setCell(sh, row, c++, r.timestamp.date(), XlsxWriter::Date);
        w.setCell(sh, row, c++, r.timestamp.time().toString(QStringLiteral("HH:mm:ss")), XlsxWriter::Cell);
        w.setCell(sh, row, c++, r.name, XlsxWriter::Cell);
        w.setCell(sh, row, c++, r.title, XlsxWriter::Cell);
        w.setCell(sh, row, c++, r.department, XlsxWriter::Cell);
        if (withStatus) {
            const DayStatus s = st.at(i);
            const XlsxWriter::Style style = s == DayStatus::Normal ? XlsxWriter::Normal
                                          : s == DayStatus::Late ? XlsxWriter::Late : XlsxWriter::Off;
            w.setCell(sh, row, c++, s == DayStatus::None ? QCoreApplication::translate("ReportBuilder", "Repeat") : statusText(s), style);
            w.setCell(sh, row, c++, late.at(i) > 0 ? QVariant(late.at(i)) : QVariant(), XlsxWriter::Number);
        }
        w.setCell(sh, row, c++, r.key, XlsxWriter::Cell);
        w.setCell(sh, row, c++, r.source, XlsxWriter::Cell);
        w.setCell(sh, row, c++, extraText(r.extraJson), XlsxWriter::Cell);
    }
    const double widths[] = { 12, 10, 18, 16, 18, 10, 12, 16, 22, 40 };
    for (int c = 0; c < h.size(); ++c) {
        int k = c;
        if (!withStatus && c >= 5)
            k = c + 2;
        w.setColumnWidth(sh, c, widths[qMin(k, 9)]);
    }
    w.freezePanes(sh, startRow + 1, 0);
    w.setAutoFilter(sh, startRow, 0, startRow + records.size(), h.size() - 1);
}

bool writeXlsx(const QString &path, const PeriodReport &rep, const QVector<CheckinRow> &records,
               const AttendanceRules &rules, const ReportOptions &opt, QString *error)
{
    XlsxWriter w;
    const QString periodText = rep.from == rep.to
            ? QLocale().toString(rep.from, QLocale::LongFormat)
            : QCoreApplication::translate("ReportBuilder", "%1 to %2").arg(rep.from.toString(QStringLiteral("yyyy-MM-dd")), rep.to.toString(QStringLiteral("yyyy-MM-dd")));
    QString ruleText = QCoreApplication::translate("ReportBuilder", "Check-in threshold %1").arg(rules.threshold.toString(QStringLiteral("HH:mm")));
    if (rules.graceMinutes > 0)
        ruleText += QCoreApplication::translate("ReportBuilder", " (grace %1 min)").arg(rules.graceMinutes);
    const QString info = QCoreApplication::translate("ReportBuilder", "Period: %1").arg(periodText) + QStringLiteral("   |   ") + opt.departmentLabel
            + QStringLiteral("   |   ") + ruleText + QStringLiteral("   |   ")
            + QCoreApplication::translate("ReportBuilder", "Working days: %1").arg(rep.workingDays) + QStringLiteral("   |   ")
            + QCoreApplication::translate("ReportBuilder", "Generated: %1").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")));

    // --- Summary
    const int sh = w.addSheet(QCoreApplication::translate("ReportBuilder", "Summary"));
    w.setCell(sh, 0, 0, opt.title, XlsxWriter::Title);
    w.setCell(sh, 1, 0, info, XlsxWriter::Muted);
    const QStringList header = summaryHeader(rep);
    const int hr = 3;
    for (int c = 0; c < header.size(); ++c)
        w.setCell(sh, hr, c, header.at(c), XlsxWriter::Header);
    int totals[64] = { 0 };
    for (int i = 0; i < rep.people.size(); ++i) {
        const PersonSummary &p = rep.people.at(i);
        const int row = hr + 1 + i;
        int c = 0;
        w.setCell(sh, row, c++, i + 1, XlsxWriter::Number);
        w.setCell(sh, row, c++, p.person.name, XlsxWriter::Cell);
        w.setCell(sh, row, c++, p.person.title, XlsxWriter::Cell);
        w.setCell(sh, row, c++, p.person.department, XlsxWriter::Cell);
        QList<int> nums;
        nums << p.workdays << p.present << p.normal << p.late << p.lateMinutes << p.absent;
        for (int k = 0; k < rep.reasonsUsed.size(); ++k)
            nums << p.absentByReason.value(rep.reasonsUsed.at(k));
        nums << p.unspecified << p.offDayCheckins;
        for (int k = 0; k < nums.size(); ++k) {
            XlsxWriter::Style st = XlsxWriter::Number;
            if (k == 3 && nums.at(k) > 0)
                st = XlsxWriter::Late;
            else if (k == 5 && nums.at(k) > 0)
                st = XlsxWriter::Absent;
            w.setCell(sh, row, c++, nums.at(k), st);
            if (k < 64)
                totals[k] += nums.at(k);
        }
        if (p.workdays > 0)
            w.setCell(sh, row, c++, p.attendanceRate(), XlsxWriter::Percent);
        else
            w.setCell(sh, row, c++, QVariant(), XlsxWriter::Cell);
    }
    {
        const int row = hr + 1 + rep.people.size();
        w.setCell(sh, row, 0, QVariant(), XlsxWriter::Bold);
        w.setCell(sh, row, 1, QCoreApplication::translate("ReportBuilder", "Total"), XlsxWriter::Bold);
        w.setCell(sh, row, 2, QVariant(), XlsxWriter::Bold);
        w.setCell(sh, row, 3, QVariant(), XlsxWriter::Bold);
        const int nNums = 6 + rep.reasonsUsed.size() + 2;
        for (int k = 0; k < nNums && k < 64; ++k)
            w.setCell(sh, row, 4 + k, totals[k], XlsxWriter::Bold);
        if (totals[0] > 0)
            w.setCell(sh, row, 4 + nNums, double(totals[1]) / double(totals[0]), XlsxWriter::Percent);
        else
            w.setCell(sh, row, 4 + nNums, QVariant(), XlsxWriter::Bold);
    }
    w.setColumnWidth(sh, 0, 6);
    w.setColumnWidth(sh, 1, 18);
    w.setColumnWidth(sh, 2, 16);
    w.setColumnWidth(sh, 3, 18);
    for (int c = 4; c < header.size(); ++c)
        w.setColumnWidth(sh, c, 11);
    w.freezePanes(sh, hr + 1, 2);
    w.setAutoFilter(sh, hr, 0, hr + rep.people.size(), header.size() - 1);

    // --- Daily detail
    if (opt.includeDetail) {
        const int ds = w.addSheet(QCoreApplication::translate("ReportBuilder", "Daily detail"));
        w.setCell(ds, 0, 0, opt.title, XlsxWriter::Title);
        w.setCell(ds, 1, 0, info, XlsxWriter::Muted);
        const int dh = 3;
        w.setCell(ds, dh, 0, QCoreApplication::translate("ReportBuilder", "Name"), XlsxWriter::Header);
        w.setCell(ds, dh, 1, QCoreApplication::translate("ReportBuilder", "Title"), XlsxWriter::Header);
        w.setCell(ds, dh, 2, QCoreApplication::translate("ReportBuilder", "Department"), XlsxWriter::Header);
        for (int d = 0; d < rep.dates.size(); ++d) {
            w.setCell(ds, dh, 3 + d, dayHeader(rep.dates.at(d)),
                      rules.isWorkday(rep.dates.at(d)) ? XlsxWriter::Header : XlsxWriter::Off);
            w.setColumnWidth(ds, 3 + d, rep.dates.size() > 7 ? 11 : 14);
        }
        for (int i = 0; i < rep.people.size(); ++i) {
            const PersonSummary &p = rep.people.at(i);
            const int row = dh + 1 + i;
            w.setCell(ds, row, 0, p.person.name, XlsxWriter::Cell);
            w.setCell(ds, row, 1, p.person.title, XlsxWriter::Cell);
            w.setCell(ds, row, 2, p.person.department, XlsxWriter::Cell);
            for (int d = 0; d < p.days.size(); ++d) {
                const DayCell &cell = p.days.at(d);
                XlsxWriter::Style st = XlsxWriter::Cell;
                switch (cell.status) {
                case DayStatus::Normal: st = XlsxWriter::Normal; break;
                case DayStatus::Late: st = XlsxWriter::Late; break;
                case DayStatus::Absent: st = cell.reason.isEmpty() ? XlsxWriter::Absent : XlsxWriter::Excused; break;
                case DayStatus::OffDay: st = XlsxWriter::Off; break;
                default: st = XlsxWriter::Cell; break;
                }
                w.setCell(ds, row, 3 + d, dayCellText(cell), st);
            }
        }
        w.setColumnWidth(ds, 0, 18);
        w.setColumnWidth(ds, 1, 16);
        w.setColumnWidth(ds, 2, 18);
        w.freezePanes(ds, dh + 1, 1);
        // legend
        const int lr = dh + 2 + rep.people.size();
        w.setCell(ds, lr, 0, QCoreApplication::translate("ReportBuilder", "Legend:"), XlsxWriter::Muted);
        w.setCell(ds, lr, 1, QCoreApplication::translate("ReportBuilder", "Normal"), XlsxWriter::Normal);
        w.setCell(ds, lr, 2, QCoreApplication::translate("ReportBuilder", "Late"), XlsxWriter::Late);
        w.setCell(ds, lr, 3, QCoreApplication::translate("ReportBuilder", "Absent"), XlsxWriter::Absent);
        w.setCell(ds, lr, 4, QCoreApplication::translate("ReportBuilder", "Absent with reason"), XlsxWriter::Excused);
        w.setCell(ds, lr, 5, QCoreApplication::translate("ReportBuilder", "Day off"), XlsxWriter::Off);
    }

    // --- Records
    if (opt.includeRecords) {
        const int rs = w.addSheet(QCoreApplication::translate("ReportBuilder", "Check-ins"));
        writeRecordsSheet(w, rs, records, rules, true, 0);
    }
    return w.save(path, error);
}

bool writeCsv(const QString &path, Table table, const PeriodReport &report, const QVector<CheckinRow> &records,
              const AttendanceRules &rules, QString *error)
{
    return CsvWriter::write(path, tableRows(table, report, records, rules), error);
}

bool writeRecordsXlsx(const QString &path, const QVector<CheckinRow> &records, const AttendanceRules &rules,
                      bool withStatus, QString *error)
{
    XlsxWriter w;
    const int sh = w.addSheet(QCoreApplication::translate("ReportBuilder", "Check-ins"));
    writeRecordsSheet(w, sh, records, rules, withStatus, 0);
    return w.save(path, error);
}

bool writeRecordsCsv(const QString &path, const QVector<CheckinRow> &records, const AttendanceRules &rules,
                     bool withStatus, QString *error)
{
    QList<QStringList> rows = tableRows(RecordsTable, PeriodReport(), records, rules);
    if (!withStatus) {
        for (int i = 0; i < rows.size(); ++i) {
            rows[i].removeAt(6);
            rows[i].removeAt(5);
        }
    }
    return CsvWriter::write(path, rows, error);
}

} // namespace ReportBuilder
