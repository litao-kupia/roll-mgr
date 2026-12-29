#include "types.h"

QString toStorageString(const QDateTime &dt)
{
    return dt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

QDateTime fromStorageString(const QString &s)
{
    return QDateTime::fromString(s, QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

bool lessByName(const QString &a, const QString &b)
{
    const int c = QString::localeAwareCompare(a, b);
    if (c != 0)
        return c < 0;
    return a < b;
}
