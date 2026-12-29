#ifndef ROLLMGR_REPORTBUILDER_H
#define ROLLMGR_REPORTBUILDER_H

#include "attendance.h"

#include <QList>
#include <QStringList>

struct ReportOptions
{
    ReportOptions() : includeDetail(true), includeRecords(true) {}
    QString title;              // e.g. "Attendance report - December 2026"
    QString departmentLabel;    // "All departments" or the department filter
    bool includeDetail;
    bool includeRecords;
};

namespace ReportBuilder {

enum Table { SummaryTable, DetailTable, RecordsTable };

// Rows (header first) of one report table, as display text.
QList<QStringList> tableRows(Table table, const PeriodReport &report, const QVector<CheckinRow> &records,
                             const AttendanceRules &rules);

bool writeXlsx(const QString &path, const PeriodReport &report, const QVector<CheckinRow> &records,
               const AttendanceRules &rules, const ReportOptions &options, QString *error);
bool writeCsv(const QString &path, Table table, const PeriodReport &report, const QVector<CheckinRow> &records,
              const AttendanceRules &rules, QString *error);

// Check-in records only (the "Export records" command).
bool writeRecordsXlsx(const QString &path, const QVector<CheckinRow> &records, const AttendanceRules &rules,
                      bool withStatus, QString *error);
bool writeRecordsCsv(const QString &path, const QVector<CheckinRow> &records, const AttendanceRules &rules,
                     bool withStatus, QString *error);

QString dayCellText(const DayCell &cell);

} // namespace ReportBuilder

#endif
