#include "attendance.h"

#include <QCoreApplication>

#include <algorithm>

AttendanceRules::AttendanceRules() : threshold(9, 0), graceMinutes(0)
{
    workdays << 1 << 2 << 3 << 4 << 5 << 6;
}

bool AttendanceRules::isWorkday(const QDate &d) const
{
    return workdays.contains(d.dayOfWeek()) && !holidays.contains(d);
}

bool AttendanceRules::isLate(const QTime &t) const
{
    return lateMinutes(t) > 0;
}

int AttendanceRules::lateMinutes(const QTime &t) const
{
    const int limitSecs = QTime(0, 0).secsTo(threshold) + graceMinutes * 60;
    const int secs = QTime(0, 0).secsTo(t);
    if (secs <= limitSecs)
        return 0;
    // minutes after the threshold itself (not after the grace period), rounded up
    const int after = secs - QTime(0, 0).secsTo(threshold);
    return (after + 59) / 60;
}

QString dayStatusText(DayStatus s)
{
    switch (s) {
    case DayStatus::Future: return QString();
    case DayStatus::Pending: return QCoreApplication::translate("Attendance", "Not yet");
    case DayStatus::OffDay: return QCoreApplication::translate("Attendance", "Day off");
    case DayStatus::Normal: return QCoreApplication::translate("Attendance", "Normal");
    case DayStatus::Late: return QCoreApplication::translate("Attendance", "Late");
    case DayStatus::Absent: return QCoreApplication::translate("Attendance", "Absent");
    default: return QString();
    }
}

namespace Attendance {

namespace {

bool personLess(const PersonSummary &a, const PersonSummary &b)
{
    if (a.person.name != b.person.name)
        return lessByName(a.person.name, b.person.name);
    return a.person.key < b.person.key;
}

} // namespace

PeriodReport compute(const QVector<Employee> &employees, const QVector<CheckinRow> &checkins,
                     const QHash<PersonDay, Absence> &absences, const QDate &from, const QDate &to,
                     const AttendanceRules &rules, const QDateTime &now, const QStringList &reasonOrder)
{
    PeriodReport rep;
    rep.from = from;
    rep.to = to;
    rep.workingDays = 0;
    for (QDate d = from; d.isValid() && d <= to; d = d.addDays(1)) {
        rep.dates.append(d);
        if (rules.isWorkday(d))
            ++rep.workingDays;
    }
    const int nDays = rep.dates.size();

    // first / last / count per person-day
    struct Agg
    {
        Agg() : count(0) {}
        QTime first, last;
        int count;
    };
    QHash<QString, QVector<Agg> > aggs;
    QHash<QString, CheckinRow> latestInfo;
    for (int i = 0; i < checkins.size(); ++i) {
        const CheckinRow &c = checkins.at(i);
        const int idx = int(from.daysTo(c.timestamp.date()));
        if (idx < 0 || idx >= nDays)
            continue;
        QVector<Agg> &v = aggs[c.key];
        if (v.isEmpty())
            v.resize(nDays);
        Agg &a = v[idx];
        const QTime t = c.timestamp.time();
        if (a.count == 0 || t < a.first)
            a.first = t;
        if (a.count == 0 || t > a.last)
            a.last = t;
        ++a.count;
        if (!latestInfo.contains(c.key) || latestInfo.value(c.key).timestamp < c.timestamp)
            latestInfo.insert(c.key, c);
    }

    QHash<QString, int> index;
    QVector<PersonSummary> people;
    for (int i = 0; i < employees.size(); ++i) {
        const Employee &e = employees.at(i);
        if (!e.active && !aggs.contains(e.key))
            continue;
        PersonSummary p;
        p.person = e;
        index.insert(e.key, people.size());
        people.append(p);
    }
    // people with check-ins who are not in the employee list
    for (QHash<QString, CheckinRow>::const_iterator it = latestInfo.constBegin(); it != latestInfo.constEnd(); ++it) {
        if (index.contains(it.key()))
            continue;
        PersonSummary p;
        p.person.key = it.key();
        p.person.name = it.value().name;
        p.person.title = it.value().title;
        p.person.department = it.value().department;
        p.person.active = false;
        p.registered = false;
        index.insert(it.key(), people.size());
        people.append(p);
    }

    const QDate today = now.date();
    const QTime nowTime = now.time();
    const QTime deadline = rules.threshold.addSecs(rules.graceMinutes * 60);
    QSet<QString> reasonsSeen;

    for (int pi = 0; pi < people.size(); ++pi) {
        PersonSummary &p = people[pi];
        p.days.resize(nDays);
        const QVector<Agg> agg = aggs.value(p.person.key);
        for (int di = 0; di < nDays; ++di) {
            const QDate d = rep.dates.at(di);
            DayCell &cell = p.days[di];
            const bool workday = rules.isWorkday(d);
            const bool hasCheckin = !agg.isEmpty() && agg.at(di).count > 0;
            const bool employed = p.registered ? (p.person.active && (!p.person.startDate.isValid() || d >= p.person.startDate))
                                               : false;
            if (hasCheckin) {
                const Agg &a = agg.at(di);
                cell.first = a.first;
                cell.last = a.last;
                cell.count = a.count;
                // on non-working days nobody is "late"
                cell.lateMinutes = workday ? rules.lateMinutes(a.first) : 0;
                cell.status = cell.lateMinutes > 0 ? DayStatus::Late : DayStatus::Normal;
                cell.offDay = !workday;
                if (workday) {
                    ++p.workdays;
                    ++p.present;
                    if (cell.status == DayStatus::Late) {
                        ++p.late;
                        p.lateMinutes += cell.lateMinutes;
                    } else {
                        ++p.normal;
                    }
                } else {
                    ++p.offDayCheckins;
                }
                continue;
            }
            if (d > today) {
                cell.status = DayStatus::Future;
                continue;
            }
            if (!employed) {
                cell.status = DayStatus::None;
                continue;
            }
            if (!workday) {
                cell.status = DayStatus::OffDay;
                continue;
            }
            if (d == today && nowTime <= deadline) {
                cell.status = DayStatus::Pending;
                continue;
            }
            cell.status = DayStatus::Absent;
            ++p.workdays;
            ++p.absent;
            const Absence ab = absences.value(PersonDay(p.person.key, d));
            cell.reason = ab.reason;
            cell.note = ab.note;
            if (ab.reason.isEmpty()) {
                ++p.unspecified;
            } else {
                p.absentByReason[ab.reason] += 1;
                reasonsSeen.insert(ab.reason);
            }
        }
    }

    // keep "unregistered" people only if they have something in this period
    QVector<PersonSummary> kept;
    for (int i = 0; i < people.size(); ++i)
        if (people.at(i).registered || people.at(i).present + people.at(i).offDayCheckins > 0)
            kept.append(people.at(i));
    std::sort(kept.begin(), kept.end(), personLess);
    rep.people = kept;

    for (int i = 0; i < reasonOrder.size(); ++i)
        if (reasonsSeen.contains(reasonOrder.at(i)))
            rep.reasonsUsed << reasonOrder.at(i);
    QStringList extra;
    for (QSet<QString>::const_iterator it = reasonsSeen.constBegin(); it != reasonsSeen.constEnd(); ++it)
        if (!rep.reasonsUsed.contains(*it))
            extra << *it;
    std::sort(extra.begin(), extra.end(), lessByName);
    rep.reasonsUsed += extra;
    return rep;
}

QVector<DayStatus> recordStatuses(const QVector<CheckinRow> &rows, const AttendanceRules &rules, QVector<int> *lateMinutes)
{
    QVector<DayStatus> out(rows.size(), DayStatus::None);
    if (lateMinutes)
        *lateMinutes = QVector<int>(rows.size(), 0);
    QHash<PersonDay, int> firstIdx;
    for (int i = 0; i < rows.size(); ++i) {
        const PersonDay pd(rows.at(i).key, rows.at(i).timestamp.date());
        QHash<PersonDay, int>::iterator it = firstIdx.find(pd);
        if (it == firstIdx.end())
            firstIdx.insert(pd, i);
        else if (rows.at(i).timestamp < rows.at(it.value()).timestamp)
            it.value() = i;
    }
    for (QHash<PersonDay, int>::const_iterator it = firstIdx.constBegin(); it != firstIdx.constEnd(); ++it) {
        const int i = it.value();
        const int late = rules.isWorkday(rows.at(i).timestamp.date()) ? rules.lateMinutes(rows.at(i).timestamp.time()) : 0;
        out[i] = late > 0 ? DayStatus::Late : DayStatus::Normal;
        if (lateMinutes)
            (*lateMinutes)[i] = late;
    }
    return out;
}

void periodBounds(PeriodType type, const QDate &anchor, QDate *from, QDate *to)
{
    switch (type) {
    case Day:
        *from = anchor;
        *to = anchor;
        break;
    case Week:
        *from = anchor.addDays(1 - anchor.dayOfWeek());
        *to = from->addDays(6);
        break;
    case Month:
        *from = QDate(anchor.year(), anchor.month(), 1);
        *to = QDate(anchor.year(), anchor.month(), anchor.daysInMonth());
        break;
    default:
        break;
    }
}

} // namespace Attendance
