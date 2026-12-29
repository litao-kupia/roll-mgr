#include "reasons.h"

#include <QCoreApplication>

namespace Reasons {

QStringList builtinCodes()
{
    return QStringList() << QStringLiteral("@health") << QStringLiteral("@personal") << QStringLiteral("@family")
                         << QStringLiteral("@other");
}

bool isBuiltin(const QString &code)
{
    return builtinCodes().contains(code);
}

QString display(const QString &code)
{
    if (code == QLatin1String("@health"))
        return QCoreApplication::translate("Reasons", "Health");
    if (code == QLatin1String("@personal"))
        return QCoreApplication::translate("Reasons", "Personal");
    if (code == QLatin1String("@family"))
        return QCoreApplication::translate("Reasons", "Family");
    if (code == QLatin1String("@other"))
        return QCoreApplication::translate("Reasons", "Other");
    return code;
}

QString codeForText(const QString &text)
{
    const QString t = text.trimmed();
    const QStringList codes = builtinCodes();
    for (int i = 0; i < codes.size(); ++i) {
        if (t.compare(display(codes.at(i)), Qt::CaseInsensitive) == 0 || t == codes.at(i)
                || t.compare(codes.at(i).mid(1), Qt::CaseInsensitive) == 0)
            return codes.at(i);
    }
    return t;
}

} // namespace Reasons
