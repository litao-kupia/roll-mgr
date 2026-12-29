#ifndef ROLLMGR_DATABASE_H
#define ROLLMGR_DATABASE_H

#include "types.h"

#include <QList>
#include <QMap>
#include <QStringList>

// SQLite storage for check-ins, employees, absence reasons and holidays.
class Database
{
public:
    Database();
    ~Database();

    bool open(const QString &path, QString *error);
    void close();
    bool isOpen() const;
    QString path() const { return m_path; }
    QString lastError() const { return m_lastError; }

    struct InsertResult
    {
        InsertResult() : inserted(0), duplicates(0), newEmployees(0) {}
        int inserted;
        int duplicates;
        int newEmployees;
    };
    bool insertCheckins(const QVector<CheckinRecord> &records, const QString &source, bool addEmployees,
                        InsertResult *result);

    // Inclusive date range; invalid dates mean "unbounded".
    QVector<CheckinRow> checkins(const QDate &from, const QDate &to) const;
    int checkinCount() const;
    bool dateRange(QDate *first, QDate *last) const;
    bool deleteCheckins(const QList<qint64> &ids);
    bool deleteAllCheckins();

    QVector<Employee> employees() const;
    bool hasEmployee(const QString &key) const;
    // originalKey empty = new employee. Renaming a key moves its check-ins and absences.
    bool saveEmployee(const Employee &e, const QString &originalKey);
    bool deleteEmployee(const QString &key, bool withCheckins);
    QStringList departments() const;

    QHash<PersonDay, Absence> absences(const QDate &from, const QDate &to) const;
    bool setAbsence(const QString &key, const QDate &day, const Absence &a);
    bool clearAbsence(const QString &key, const QDate &day);

    QMap<QDate, QString> holidays() const;
    bool setHolidays(const QMap<QDate, QString> &holidays);

    bool backupTo(const QString &file, QString *error) const;

private:
    bool exec(const QString &sql);
    bool createSchema();

    QString m_connection;
    QString m_path;
    mutable QString m_lastError;
};

#endif
