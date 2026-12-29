#include "appsettings.h"
#include "reasons.h"

#include <QDir>
#include <QTextCodec>

#include <algorithm>

AppSettings::AppSettings(const QString &iniPath) : m_settings(iniPath, QSettings::IniFormat)
{
    m_settings.setIniCodec(QTextCodec::codecForName("UTF-8"));
}

QString AppSettings::iniPath() const
{
    return m_settings.fileName();
}

QTime AppSettings::threshold() const
{
    const QTime t = QTime::fromString(m_settings.value(QStringLiteral("rules/threshold"), QStringLiteral("09:00")).toString(),
                                      QStringLiteral("HH:mm"));
    return t.isValid() ? t : QTime(9, 0);
}

void AppSettings::setThreshold(const QTime &t)
{
    m_settings.setValue(QStringLiteral("rules/threshold"), t.toString(QStringLiteral("HH:mm")));
}

int AppSettings::graceMinutes() const
{
    return qBound(0, m_settings.value(QStringLiteral("rules/graceMinutes"), 0).toInt(), 240);
}

void AppSettings::setGraceMinutes(int m)
{
    m_settings.setValue(QStringLiteral("rules/graceMinutes"), m);
}

QList<int> AppSettings::workdays() const
{
    const QString s = m_settings.value(QStringLiteral("rules/workdays"), QStringLiteral("1,2,3,4,5,6")).toString();
    QList<int> out;
    const QStringList parts = s.split(QLatin1Char(','));
    for (int i = 0; i < parts.size(); ++i) {
        bool ok = false;
        const int d = parts.at(i).trimmed().toInt(&ok);
        if (ok && d >= 1 && d <= 7 && !out.contains(d))
            out << d;
    }
    std::sort(out.begin(), out.end());
    return out;
}

void AppSettings::setWorkdays(const QList<int> &days)
{
    QStringList parts;
    for (int i = 0; i < days.size(); ++i)
        parts << QString::number(days.at(i));
    m_settings.setValue(QStringLiteral("rules/workdays"), parts.join(QLatin1Char(',')));
}

AttendanceRules AppSettings::rules(const QMap<QDate, QString> &holidays) const
{
    AttendanceRules r;
    r.threshold = threshold();
    r.graceMinutes = graceMinutes();
    r.workdays = workdays();
    for (QMap<QDate, QString>::const_iterator it = holidays.constBegin(); it != holidays.constEnd(); ++it)
        r.holidays.insert(it.key());
    return r;
}

QStringList AppSettings::absenceReasons() const
{
    if (!m_settings.contains(QStringLiteral("reasons/list")))
        return Reasons::builtinCodes();
    QStringList list = m_settings.value(QStringLiteral("reasons/list")).toStringList();
    list.removeAll(QString());
    return list;
}

void AppSettings::setAbsenceReasons(const QStringList &codes)
{
    m_settings.setValue(QStringLiteral("reasons/list"), codes);
}

ImportProfile AppSettings::importProfile() const
{
    ImportProfile p;
    for (int f = 0; f < ImportProfile::FieldCount; ++f) {
        const QString key = QStringLiteral("import/aliases/") + ImportProfile::fieldKey(ImportProfile::Field(f));
        if (m_settings.contains(key)) {
            QStringList al = m_settings.value(key).toStringList();
            al.removeAll(QString());
            p.setAliases(ImportProfile::Field(f), al);
        }
    }
    if (m_settings.contains(QStringLiteral("import/timestampFormats"))) {
        QStringList fmts = m_settings.value(QStringLiteral("import/timestampFormats")).toStringList();
        fmts.removeAll(QString());
        if (!fmts.isEmpty())
            p.setTimestampFormats(fmts);
    }
    p.setIdentityHeader(m_settings.value(QStringLiteral("import/identityHeader")).toString());
    return p;
}

void AppSettings::setImportProfile(const ImportProfile &p)
{
    for (int f = 0; f < ImportProfile::FieldCount; ++f) {
        const ImportProfile::Field field = ImportProfile::Field(f);
        const QString key = QStringLiteral("import/aliases/") + ImportProfile::fieldKey(field);
        if (p.aliases(field) == ImportProfile::defaultAliases(field))
            m_settings.remove(key);
        else
            m_settings.setValue(key, p.aliases(field));
    }
    if (p.timestampFormats() == ImportProfile::defaultTimestampFormats())
        m_settings.remove(QStringLiteral("import/timestampFormats"));
    else
        m_settings.setValue(QStringLiteral("import/timestampFormats"), p.timestampFormats());
    m_settings.setValue(QStringLiteral("import/identityHeader"), p.identityHeader());
}

QString AppSettings::csvEncoding() const
{
    return m_settings.value(QStringLiteral("import/csvEncoding"), QStringLiteral("auto")).toString();
}

void AppSettings::setCsvEncoding(const QString &e)
{
    m_settings.setValue(QStringLiteral("import/csvEncoding"), e);
}

bool AppSettings::autoAddEmployees() const
{
    return m_settings.value(QStringLiteral("import/autoAddEmployees"), true).toBool();
}

void AppSettings::setAutoAddEmployees(bool on)
{
    m_settings.setValue(QStringLiteral("import/autoAddEmployees"), on);
}

QString AppSettings::language() const
{
    return m_settings.value(QStringLiteral("ui/language"), QStringLiteral("en")).toString();
}

void AppSettings::setLanguage(const QString &code)
{
    m_settings.setValue(QStringLiteral("ui/language"), code);
}

QString AppSettings::databasePath(const QString &dataDir) const
{
    const QString p = m_settings.value(QStringLiteral("data/database")).toString();
    if (!p.isEmpty())
        return QDir(dataDir).absoluteFilePath(p);
    return QDir(dataDir).filePath(QStringLiteral("roll-mgr.db"));
}

void AppSettings::setDatabasePath(const QString &path)
{
    m_settings.setValue(QStringLiteral("data/database"), path);
}

QString AppSettings::lastDirectory(const QString &kind) const
{
    return m_settings.value(QStringLiteral("ui/lastDir/") + kind).toString();
}

void AppSettings::setLastDirectory(const QString &kind, const QString &dir)
{
    m_settings.setValue(QStringLiteral("ui/lastDir/") + kind, dir);
}

QVariant AppSettings::value(const QString &key, const QVariant &def) const
{
    return m_settings.value(key, def);
}

void AppSettings::setValue(const QString &key, const QVariant &v)
{
    m_settings.setValue(key, v);
}

void AppSettings::sync()
{
    m_settings.sync();
}
