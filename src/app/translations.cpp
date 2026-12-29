#include "translations.h"

#include <QCoreApplication>
#include <QDir>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

namespace Translations {

QStringList searchDirs(const QString &dataDir)
{
    QStringList dirs;
    dirs << QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("translations"))
         << QDir(dataDir).filePath(QStringLiteral("translations"));
#ifdef Q_OS_MAC
    dirs << QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("../Resources/translations"));
#endif
    return dirs;
}

QList<QPair<QString, QString> > available(const QString &dataDir)
{
    QList<QPair<QString, QString> > out;
    out << qMakePair(QStringLiteral("en"), QStringLiteral("English"));
    QStringList seen;
    seen << QStringLiteral("en");
    const QStringList dirs = searchDirs(dataDir);
    for (int d = 0; d < dirs.size(); ++d) {
        const QStringList files = QDir(dirs.at(d)).entryList(QStringList() << QStringLiteral("rollmgr_*.qm"), QDir::Files,
                                                            QDir::Name);
        for (int i = 0; i < files.size(); ++i) {
            QString code = files.at(i).mid(8);
            code.chop(3);
            if (code.isEmpty() || seen.contains(code))
                continue;
            seen << code;
            const QLocale loc(code);
            QString name = loc.nativeLanguageName();
            if (code.contains(QLatin1Char('_')) && !loc.nativeCountryName().isEmpty())
                name += QStringLiteral(" (") + loc.nativeCountryName() + QLatin1Char(')');
            if (name.isEmpty())
                name = code;
            out << qMakePair(code, name);
        }
    }
    return out;
}

bool install(const QString &code, const QString &dataDir)
{
    if (code.isEmpty() || code == QLatin1String("en")) {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        return true;
    }
    const QStringList dirs = searchDirs(dataDir);
    QTranslator *app = new QTranslator(qApp);
    bool loaded = false;
    for (int d = 0; d < dirs.size() && !loaded; ++d)
        loaded = app->load(QStringLiteral("rollmgr_") + code, dirs.at(d));
    if (!loaded) {
        delete app;
        return false;
    }
    QCoreApplication::installTranslator(app);

    // Qt's own strings (standard buttons, dialogs)
    QStringList qtDirs = dirs;
    qtDirs << QLibraryInfo::location(QLibraryInfo::TranslationsPath);
    const char *bases[] = { "qtbase_", "qt_" };
    for (int b = 0; b < 2; ++b) {
        QTranslator *qt = new QTranslator(qApp);
        bool ok = false;
        for (int d = 0; d < qtDirs.size() && !ok; ++d)
            ok = qt->load(QString::fromLatin1(bases[b]) + code, qtDirs.at(d));
        if (ok) {
            QCoreApplication::installTranslator(qt);
            break;
        }
        delete qt;
    }
    QLocale::setDefault(QLocale(code));
    return true;
}

} // namespace Translations
