#ifndef ROLLMGR_APPSETTINGS_H
#define ROLLMGR_APPSETTINGS_H

#include "attendance.h"
#include "importprofile.h"

#include <QSettings>
#include <QString>
#include <QStringList>

// Application settings, stored in an INI file in the data directory.
class AppSettings
{
public:
    explicit AppSettings(const QString &iniPath);

    QString iniPath() const;

    // --- check-in rules
    QTime threshold() const;
    void setThreshold(const QTime &t);
    int graceMinutes() const;
    void setGraceMinutes(int m);
    QList<int> workdays() const;
    void setWorkdays(const QList<int> &days);
    AttendanceRules rules(const QMap<QDate, QString> &holidays) const;

    // --- absence reasons (codes)
    QStringList absenceReasons() const;
    void setAbsenceReasons(const QStringList &codes);

    // --- import
    ImportProfile importProfile() const;
    void setImportProfile(const ImportProfile &p);
    QString csvEncoding() const;
    void setCsvEncoding(const QString &e);
    bool autoAddEmployees() const;
    void setAutoAddEmployees(bool on);

    // --- user interface
    QString language() const;               // "en", "zh_CN", ...
    void setLanguage(const QString &code);
    QString databasePath(const QString &dataDir) const;
    void setDatabasePath(const QString &path);
    QString lastDirectory(const QString &kind) const;
    void setLastDirectory(const QString &kind, const QString &dir);

    QVariant value(const QString &key, const QVariant &def = QVariant()) const;
    void setValue(const QString &key, const QVariant &v);
    void sync();

private:
    mutable QSettings m_settings;
};

#endif
