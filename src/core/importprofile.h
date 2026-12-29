#ifndef ROLLMGR_IMPORTPROFILE_H
#define ROLLMGR_IMPORTPROFILE_H

#include <QDateTime>
#include <QMap>
#include <QStringList>
#include <QVariant>
#include <QVector>

// Describes how the columns of an export file map onto check-in fields.
// Everything here is configurable at runtime (Settings > Import), so a different
// export layout never needs a rebuild.
class ImportProfile
{
public:
    enum Field {
        Identity = 0,   // optional: column that uniquely identifies a person (employee no., card no.)
        Name,
        Title,
        Department,
        Timestamp,      // date + time in one column
        Date,           // alternative: separate date column...
        Time,           // ...and time column
        FieldCount
    };

    ImportProfile();

    static QString fieldKey(Field f);           // stable settings key, e.g. "name"
    static QString fieldLabel(Field f);         // translated label
    static QStringList defaultAliases(Field f);
    static QStringList defaultTimestampFormats();

    QStringList aliases(Field f) const { return m_aliases.value(f); }
    void setAliases(Field f, const QStringList &aliases) { m_aliases[f] = aliases; }

    QStringList timestampFormats() const { return m_formats; }
    void setTimestampFormats(const QStringList &formats) { m_formats = formats; }

    // Header of the identity column. Empty: people are identified by name.
    QString identityHeader() const { return m_identityHeader; }
    void setIdentityHeader(const QString &h) { m_identityHeader = h; }

    // Column index per field (-1 = not mapped) for the given header row.
    QVector<int> detectColumns(const QStringList &headers) const;

    // Value conversion helpers; return invalid values on failure.
    QDateTime parseTimestamp(const QVariant &v) const;
    QDate parseDate(const QVariant &v) const;
    QTime parseTime(const QVariant &v) const;

    static QString normalizeHeader(const QString &h);

private:
    QMap<int, QStringList> m_aliases;
    QStringList m_formats;
    QString m_identityHeader;
};

#endif
