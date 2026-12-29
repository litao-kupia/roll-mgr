#include "database.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include <algorithm>

namespace {

const int kSchemaVersion = 1;
int g_connectionCounter = 0;

QString dayString(const QDate &d)
{
    return d.toString(QStringLiteral("yyyy-MM-dd"));
}

QDate parseDay(const QString &s)
{
    return QDate::fromString(s, QStringLiteral("yyyy-MM-dd"));
}

} // namespace

Database::Database()
{
    m_connection = QStringLiteral("rollmgr_%1").arg(++g_connectionCounter);
}

Database::~Database()
{
    close();
}

bool Database::open(const QString &path, QString *error)
{
    close();
    QFileInfo fi(path);
    QDir().mkpath(fi.absolutePath());
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
        db.setDatabaseName(path);
        if (!db.open()) {
            if (error)
                *error = db.lastError().text();
            m_lastError = db.lastError().text();
        } else {
            m_path = path;
        }
    }
    if (m_path.isEmpty()) {
        QSqlDatabase::removeDatabase(m_connection);
        return false;
    }
    exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    exec(QStringLiteral("PRAGMA synchronous = NORMAL"));
    if (!createSchema()) {
        if (error)
            *error = m_lastError;
        close();
        return false;
    }
    return true;
}

void Database::close()
{
    if (QSqlDatabase::contains(m_connection)) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connection, false);
            if (db.isOpen())
                db.close();
        }
        QSqlDatabase::removeDatabase(m_connection);
    }
    m_path.clear();
}

bool Database::isOpen() const
{
    return !m_path.isEmpty() && QSqlDatabase::database(m_connection, false).isOpen();
}

bool Database::exec(const QString &sql)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (!q.exec(sql)) {
        m_lastError = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::createSchema()
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    const char *stmts[] = {
        "CREATE TABLE IF NOT EXISTS meta (key TEXT PRIMARY KEY, value TEXT)",
        "CREATE TABLE IF NOT EXISTS checkins ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " person_key TEXT NOT NULL,"
        " name TEXT NOT NULL,"
        " title TEXT,"
        " department TEXT,"
        " ts TEXT NOT NULL,"
        " extra TEXT,"
        " source TEXT,"
        " imported_at TEXT,"
        " UNIQUE(person_key, ts))",
        "CREATE INDEX IF NOT EXISTS idx_checkins_ts ON checkins(ts)",
        "CREATE TABLE IF NOT EXISTS employees ("
        " person_key TEXT PRIMARY KEY,"
        " name TEXT NOT NULL,"
        " title TEXT,"
        " department TEXT,"
        " start_date TEXT,"
        " active INTEGER NOT NULL DEFAULT 1,"
        " note TEXT)",
        "CREATE TABLE IF NOT EXISTS absences ("
        " person_key TEXT NOT NULL,"
        " day TEXT NOT NULL,"
        " reason TEXT NOT NULL,"
        " note TEXT,"
        " PRIMARY KEY(person_key, day))",
        "CREATE TABLE IF NOT EXISTS holidays (day TEXT PRIMARY KEY, description TEXT)",
    };
    for (size_t i = 0; i < sizeof(stmts) / sizeof(stmts[0]); ++i) {
        if (!exec(QString::fromLatin1(stmts[i]))) {
            db.rollback();
            return false;
        }
    }
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO meta(key, value) VALUES('schema_version', ?)"));
    q.addBindValue(QString::number(kSchemaVersion));
    q.exec();
    return db.commit();
}

bool Database::insertCheckins(const QVector<CheckinRecord> &records, const QString &source, bool addEmployees,
                              InsertResult *result)
{
    InsertResult res;
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    if (!db.transaction()) {
        m_lastError = db.lastError().text();
        return false;
    }
    const QString now = toStorageString(QDateTime::currentDateTime());
    QSqlQuery ins(db);
    ins.prepare(QStringLiteral("INSERT OR IGNORE INTO checkins(person_key, name, title, department, ts, extra, source, imported_at)"
                               " VALUES(?, ?, ?, ?, ?, ?, ?, ?)"));

    // latest record and first day per person in this batch
    QHash<QString, int> latest;
    QDate batchFirst; // new people are counted from the first day covered by the import

    for (int i = 0; i < records.size(); ++i) {
        const CheckinRecord &r = records.at(i);
        ins.addBindValue(r.key);
        ins.addBindValue(r.name);
        ins.addBindValue(r.title);
        ins.addBindValue(r.department);
        ins.addBindValue(toStorageString(r.timestamp));
        ins.addBindValue(r.extraJson.isEmpty() ? QVariant(QVariant::String) : QVariant(r.extraJson));
        ins.addBindValue(source);
        ins.addBindValue(now);
        if (!ins.exec()) {
            m_lastError = ins.lastError().text();
            db.rollback();
            return false;
        }
        if (ins.numRowsAffected() > 0)
            ++res.inserted;
        else
            ++res.duplicates;
        if (!latest.contains(r.key) || records.at(latest.value(r.key)).timestamp < r.timestamp)
            latest.insert(r.key, i);
        if (!batchFirst.isValid() || r.timestamp.date() < batchFirst)
            batchFirst = r.timestamp.date();
    }

    QSqlQuery exists(db);
    exists.prepare(QStringLiteral("SELECT start_date FROM employees WHERE person_key = ?"));
    QSqlQuery addEmp(db);
    addEmp.prepare(QStringLiteral("INSERT INTO employees(person_key, name, title, department, start_date, active)"
                                  " VALUES(?, ?, ?, ?, ?, 1)"));
    QSqlQuery lowerStart(db);
    lowerStart.prepare(QStringLiteral("UPDATE employees SET start_date = ? WHERE person_key = ? AND start_date IS NOT NULL"
                                      " AND start_date > ?"));
    QSqlQuery maxTs(db);
    maxTs.prepare(QStringLiteral("SELECT MAX(ts) FROM checkins WHERE person_key = ?"));
    QSqlQuery refresh(db);
    refresh.prepare(QStringLiteral("UPDATE employees SET name = ?,"
                                   " title = CASE WHEN ? <> '' THEN ? ELSE title END,"
                                   " department = CASE WHEN ? <> '' THEN ? ELSE department END"
                                   " WHERE person_key = ?"));

    for (QHash<QString, int>::const_iterator it = latest.constBegin(); it != latest.constEnd(); ++it) {
        const CheckinRecord &r = records.at(it.value());
        const QString day = dayString(batchFirst);
        exists.addBindValue(it.key());
        exists.exec();
        const bool known = exists.next();
        exists.finish();
        if (!known) {
            if (!addEmployees)
                continue;
            addEmp.addBindValue(r.key);
            addEmp.addBindValue(r.name);
            addEmp.addBindValue(r.title);
            addEmp.addBindValue(r.department);
            addEmp.addBindValue(day);
            if (addEmp.exec())
                ++res.newEmployees;
            continue;
        }
        lowerStart.addBindValue(day);
        lowerStart.addBindValue(it.key());
        lowerStart.addBindValue(day);
        lowerStart.exec();
        // keep name/title/department current when this batch holds the newest record
        maxTs.addBindValue(it.key());
        maxTs.exec();
        QString newest;
        if (maxTs.next())
            newest = maxTs.value(0).toString();
        maxTs.finish();
        if (newest == toStorageString(r.timestamp)) {
            refresh.addBindValue(r.name);
            refresh.addBindValue(r.title);
            refresh.addBindValue(r.title);
            refresh.addBindValue(r.department);
            refresh.addBindValue(r.department);
            refresh.addBindValue(it.key());
            refresh.exec();
        }
    }
    if (!db.commit()) {
        m_lastError = db.lastError().text();
        db.rollback();
        return false;
    }
    if (result)
        *result = res;
    return true;
}

QVector<CheckinRow> Database::checkins(const QDate &from, const QDate &to) const
{
    QVector<CheckinRow> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    QString sql = QStringLiteral("SELECT id, person_key, name, title, department, ts, extra, source FROM checkins");
    QStringList where;
    if (from.isValid())
        where << QStringLiteral("ts >= ?");
    if (to.isValid())
        where << QStringLiteral("ts < ?");
    if (!where.isEmpty())
        sql += QStringLiteral(" WHERE ") + where.join(QStringLiteral(" AND "));
    sql += QStringLiteral(" ORDER BY ts, name");
    q.prepare(sql);
    if (from.isValid())
        q.addBindValue(QString(dayString(from) + QStringLiteral(" 00:00:00")));
    if (to.isValid())
        q.addBindValue(QString(dayString(to.addDays(1)) + QStringLiteral(" 00:00:00")));
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return out;
    }
    while (q.next()) {
        CheckinRow r;
        r.id = q.value(0).toLongLong();
        r.key = q.value(1).toString();
        r.name = q.value(2).toString();
        r.title = q.value(3).toString();
        r.department = q.value(4).toString();
        r.timestamp = fromStorageString(q.value(5).toString());
        r.extraJson = q.value(6).toString();
        r.source = q.value(7).toString();
        out.append(r);
    }
    return out;
}

int Database::checkinCount() const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM checkins")) && q.next())
        return q.value(0).toInt();
    return 0;
}

bool Database::dateRange(QDate *first, QDate *last) const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (q.exec(QStringLiteral("SELECT MIN(ts), MAX(ts) FROM checkins")) && q.next() && !q.value(0).isNull()) {
        if (first)
            *first = fromStorageString(q.value(0).toString()).date();
        if (last)
            *last = fromStorageString(q.value(1).toString()).date();
        return true;
    }
    return false;
}

bool Database::deleteCheckins(const QList<qint64> &ids)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM checkins WHERE id = ?"));
    for (int i = 0; i < ids.size(); ++i) {
        q.addBindValue(ids.at(i));
        if (!q.exec()) {
            m_lastError = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

bool Database::deleteAllCheckins()
{
    return exec(QStringLiteral("DELETE FROM checkins"));
}

QVector<Employee> Database::employees() const
{
    QVector<Employee> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (!q.exec(QStringLiteral("SELECT person_key, name, title, department, start_date, active, note FROM employees"))) {
        m_lastError = q.lastError().text();
        return out;
    }
    while (q.next()) {
        Employee e;
        e.key = q.value(0).toString();
        e.name = q.value(1).toString();
        e.title = q.value(2).toString();
        e.department = q.value(3).toString();
        e.startDate = parseDay(q.value(4).toString());
        e.active = q.value(5).toInt() != 0;
        e.note = q.value(6).toString();
        out.append(e);
    }
    return out;
}

bool Database::hasEmployee(const QString &key) const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT 1 FROM employees WHERE person_key = ?"));
    q.addBindValue(key);
    return q.exec() && q.next();
}

bool Database::saveEmployee(const Employee &e, const QString &originalKey)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    if (!originalKey.isEmpty() && originalKey != e.key) {
        if (hasEmployee(e.key)) {
            m_lastError = QCoreApplication::translate("Database", "Another person already uses the identity \"%1\".").arg(e.key);
            db.rollback();
            return false;
        }
        const char *moves[] = { "UPDATE OR IGNORE checkins SET person_key = ? WHERE person_key = ?",
                                "UPDATE OR IGNORE absences SET person_key = ? WHERE person_key = ?",
                                "UPDATE employees SET person_key = ? WHERE person_key = ?" };
        for (int i = 0; i < 3; ++i) {
            q.prepare(QString::fromLatin1(moves[i]));
            q.addBindValue(e.key);
            q.addBindValue(originalKey);
            if (!q.exec()) {
                m_lastError = q.lastError().text();
                db.rollback();
                return false;
            }
        }
        // rows that collided with existing rows of the new key are duplicates
        const char *cleanup[] = { "DELETE FROM checkins WHERE person_key = ?", "DELETE FROM absences WHERE person_key = ?" };
        for (int i = 0; i < 2; ++i) {
            q.prepare(QString::fromLatin1(cleanup[i]));
            q.addBindValue(originalKey);
            q.exec();
        }
    } else if (originalKey.isEmpty() && hasEmployee(e.key)) {
        m_lastError = QCoreApplication::translate("Database", "Another person already uses the identity \"%1\".").arg(e.key);
        db.rollback();
        return false;
    }
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO employees(person_key, name, title, department, start_date, active, note)"
                             " VALUES(?, ?, ?, ?, ?, ?, ?)"));
    q.addBindValue(e.key);
    q.addBindValue(e.name);
    q.addBindValue(e.title);
    q.addBindValue(e.department);
    q.addBindValue(e.startDate.isValid() ? QVariant(dayString(e.startDate)) : QVariant(QVariant::String));
    q.addBindValue(e.active ? 1 : 0);
    q.addBindValue(e.note);
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        db.rollback();
        return false;
    }
    return db.commit();
}

bool Database::deleteEmployee(const QString &key, bool withCheckins)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    QStringList stmts;
    stmts << QStringLiteral("DELETE FROM employees WHERE person_key = ?")
          << QStringLiteral("DELETE FROM absences WHERE person_key = ?");
    if (withCheckins)
        stmts << QStringLiteral("DELETE FROM checkins WHERE person_key = ?");
    for (int i = 0; i < stmts.size(); ++i) {
        q.prepare(stmts.at(i));
        q.addBindValue(key);
        if (!q.exec()) {
            m_lastError = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

QStringList Database::departments() const
{
    QStringList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (q.exec(QStringLiteral("SELECT DISTINCT department FROM employees WHERE department IS NOT NULL AND department <> ''"
                              " UNION SELECT DISTINCT department FROM checkins WHERE department IS NOT NULL AND department <> ''"))) {
        while (q.next())
            out << q.value(0).toString();
    }
    std::sort(out.begin(), out.end(), lessByName);
    out.removeDuplicates();
    return out;
}

QHash<PersonDay, Absence> Database::absences(const QDate &from, const QDate &to) const
{
    QHash<PersonDay, Absence> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT person_key, day, reason, note FROM absences WHERE day >= ? AND day <= ?"));
    q.addBindValue(from.isValid() ? dayString(from) : QStringLiteral("0000-00-00"));
    q.addBindValue(to.isValid() ? dayString(to) : QStringLiteral("9999-99-99"));
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return out;
    }
    while (q.next()) {
        Absence a;
        a.reason = q.value(2).toString();
        a.note = q.value(3).toString();
        out.insert(PersonDay(q.value(0).toString(), parseDay(q.value(1).toString())), a);
    }
    return out;
}

bool Database::setAbsence(const QString &key, const QDate &day, const Absence &a)
{
    if (a.reason.trimmed().isEmpty() && a.note.trimmed().isEmpty())
        return clearAbsence(key, day);
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO absences(person_key, day, reason, note) VALUES(?, ?, ?, ?)"));
    q.addBindValue(key);
    q.addBindValue(dayString(day));
    q.addBindValue(a.reason);
    q.addBindValue(a.note);
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::clearAbsence(const QString &key, const QDate &day)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM absences WHERE person_key = ? AND day = ?"));
    q.addBindValue(key);
    q.addBindValue(dayString(day));
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return false;
    }
    return true;
}

QMap<QDate, QString> Database::holidays() const
{
    QMap<QDate, QString> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (q.exec(QStringLiteral("SELECT day, description FROM holidays"))) {
        while (q.next())
            out.insert(parseDay(q.value(0).toString()), q.value(1).toString());
    }
    return out;
}

bool Database::setHolidays(const QMap<QDate, QString> &holidays)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("DELETE FROM holidays"))) {
        m_lastError = q.lastError().text();
        db.rollback();
        return false;
    }
    q.prepare(QStringLiteral("INSERT INTO holidays(day, description) VALUES(?, ?)"));
    for (QMap<QDate, QString>::const_iterator it = holidays.constBegin(); it != holidays.constEnd(); ++it) {
        q.addBindValue(dayString(it.key()));
        q.addBindValue(it.value());
        if (!q.exec()) {
            m_lastError = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

bool Database::backupTo(const QString &file, QString *error) const
{
    if (QFile::exists(file))
        QFile::remove(file);
    if (!QFile::copy(m_path, file)) {
        if (error)
            *error = QCoreApplication::translate("Database", "Cannot copy the database to %1.").arg(file);
        return false;
    }
    return true;
}
