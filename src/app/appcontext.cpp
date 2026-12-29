#include "appcontext.h"

#include <QDir>

AppContext::AppContext(const QString &dataDir, QObject *parent)
    : QObject(parent), m_dataDir(dataDir), m_settings(QDir(dataDir).filePath(QStringLiteral("roll-mgr.ini")))
{
}

AppContext::~AppContext()
{
    m_settings.sync();
    m_db.close();
}

bool AppContext::openDatabase(QString *error)
{
    return m_db.open(m_settings.databasePath(m_dataDir), error);
}

AttendanceRules AppContext::rules() const
{
    return m_settings.rules(const_cast<Database &>(m_db).holidays());
}

QStringList AppContext::reasonCodes() const
{
    return m_settings.absenceReasons();
}
