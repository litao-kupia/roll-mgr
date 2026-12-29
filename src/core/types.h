#ifndef ROLLMGR_TYPES_H
#define ROLLMGR_TYPES_H

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QPair>
#include <QString>
#include <QVector>

// One check-in event as read from an import file.
struct CheckinRecord
{
    QString key;        // identity of the person (identity column value, or the name)
    QString name;
    QString title;
    QString department;
    QDateTime timestamp;
    QString extraJson;  // unmapped columns, JSON object {"header": "value"}
};

// A check-in stored in the database.
struct CheckinRow : public CheckinRecord
{
    CheckinRow() : id(0) {}
    qint64 id;
    QString source;     // file name it was imported from
};

struct Employee
{
    Employee() : active(true) {}
    QString key;
    QString name;
    QString title;
    QString department;
    QDate startDate;    // invalid = counted from the beginning of any period
    bool active;
    QString note;
};

struct Absence
{
    QString reason;     // reason code (see reasons.h)
    QString note;
};

typedef QPair<QString, QDate> PersonDay;

// "yyyy-MM-dd HH:mm:ss", the storage format for timestamps.
QString toStorageString(const QDateTime &dt);
QDateTime fromStorageString(const QString &s);

// Locale-aware comparison used for every "sort by name".
bool lessByName(const QString &a, const QString &b);

#endif
