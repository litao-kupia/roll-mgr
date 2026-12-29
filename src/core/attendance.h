#ifndef ROLLMGR_ATTENDANCE_H
#define ROLLMGR_ATTENDANCE_H

#include "types.h"

#include <QList>
#include <QMap>
#include <QSet>
#include <QStringList>

struct AttendanceRules
{
    AttendanceRules();
    QTime threshold;            // standard check-in time
    int graceMinutes;           // tolerance after the threshold
    QList<int> workdays;        // Qt::DayOfWeek values (1 = Monday ... 7 = Sunday)
    QSet<QDate> holidays;

    bool isWorkday(const QDate &d) const;
    bool isLate(const QTime &firstCheckin) const;
    int lateMinutes(const QTime &firstCheckin) const;
};

enum class DayStatus {
    None,       // not employed on that day / nothing to report
    Future,     // after today
    Pending,    // today, before the threshold, no check-in yet
    OffDay,     // non-working day without check-in
    Normal,
    Late,
    Absent      // working day without check-in (reason optional)
};

QString dayStatusText(DayStatus s);

struct DayCell
{
    DayCell() : status(DayStatus::None), count(0), lateMinutes(0), offDay(false) {}
    DayStatus status;
    QTime first;
    QTime last;
    int count;
    int lateMinutes;
    bool offDay;            // check-in on a non-working day
    QString reason;         // absence reason code
    QString note;
};

struct PersonSummary
{
    PersonSummary()
        : workdays(0), present(0), normal(0), late(0), lateMinutes(0), absent(0), unspecified(0), offDayCheckins(0),
          registered(true)
    {
    }
    Employee person;
    QVector<DayCell> days;          // one per day of the period
    int workdays;                   // expected working days (past and today)
    int present;                    // working days with a check-in
    int normal;
    int late;
    int lateMinutes;
    int absent;
    QMap<QString, int> absentByReason;
    int unspecified;                // absences without a reason
    int offDayCheckins;
    bool registered;                // false: appears in check-ins but not in the employee list

    double attendanceRate() const { return workdays > 0 ? double(present) / double(workdays) : 0.0; }
};

struct PeriodReport
{
    QDate from;
    QDate to;
    QVector<QDate> dates;
    QVector<PersonSummary> people;  // sorted by name
    QStringList reasonsUsed;        // reason codes present in this period, ordered
    int workingDays;                // working days in the period (calendar, ignoring employment)
};

namespace Attendance {

// Build the per-person, per-day status table for [from, to].
// Inactive employees are only listed when they have check-ins in the period.
PeriodReport compute(const QVector<Employee> &employees, const QVector<CheckinRow> &checkins,
                     const QHash<PersonDay, Absence> &absences, const QDate &from, const QDate &to,
                     const AttendanceRules &rules, const QDateTime &now, const QStringList &reasonOrder);

// Status of each individual check-in: the first of a person's day is Normal/Late,
// later ones are repeats (returned as DayStatus::None).
QVector<DayStatus> recordStatuses(const QVector<CheckinRow> &rows, const AttendanceRules &rules,
                                  QVector<int> *lateMinutes = 0);

enum PeriodType { Day, Week, Month, Custom };
void periodBounds(PeriodType type, const QDate &anchor, QDate *from, QDate *to);

} // namespace Attendance

#endif
