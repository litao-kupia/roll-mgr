#ifndef ROLLMGR_APPCONTEXT_H
#define ROLLMGR_APPCONTEXT_H

#include "appsettings.h"
#include "attendance.h"
#include "database.h"

#include <QObject>

// Shared state for all windows: database, settings and change notifications.
class AppContext : public QObject
{
    Q_OBJECT
public:
    AppContext(const QString &dataDir, QObject *parent = 0);
    ~AppContext();

    QString dataDir() const { return m_dataDir; }
    Database *db() { return &m_db; }
    AppSettings *settings() { return &m_settings; }

    bool openDatabase(QString *error);
    AttendanceRules rules() const;
    QStringList reasonCodes() const;

    void notifyDataChanged() { emit dataChanged(); }
    void notifySettingsChanged() { emit settingsChanged(); }

signals:
    void dataChanged();
    void settingsChanged();

private:
    QString m_dataDir;
    AppSettings m_settings;
    Database m_db;
};

#endif
