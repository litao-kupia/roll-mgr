#include "appcontext.h"
#include "mainwindow.h"
#include "translations.h"
#include "version.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QMessageBox>
#include <QStandardPaths>

// Data folder: "data" next to the program when it exists (portable mode),
// otherwise the per-user application data folder (%APPDATA%\roll-mgr on Windows).
static QString dataDirectory()
{
    const QDir appDir(QCoreApplication::applicationDirPath());
    if (appDir.exists(QStringLiteral("data")) || QFileInfo(appDir.filePath(QStringLiteral("portable.txt"))).exists()) {
        appDir.mkpath(QStringLiteral("data"));
        return appDir.filePath(QStringLiteral("data"));
    }
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty())
        dir = QDir::home().filePath(QStringLiteral(".roll-mgr"));
    QDir().mkpath(dir);
    return dir;
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("roll-mgr"));
    QApplication::setApplicationDisplayName(QStringLiteral("Roll Manager"));
    QApplication::setApplicationVersion(QStringLiteral(ROLLMGR_VERSION));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));

    const QString dataDir = dataDirectory();
    AppContext ctx(dataDir);
    Translations::install(ctx.settings()->language(), dataDir);

    QString error;
    if (!ctx.openDatabase(&error)) {
        QMessageBox::critical(0, QApplication::translate("main", "Roll Manager"),
                              QApplication::translate("main", "The database could not be opened:\n%1\n\n%2")
                                      .arg(QDir::toNativeSeparators(ctx.settings()->databasePath(dataDir)), error));
        return 1;
    }

    MainWindow w(&ctx);
    w.show();

    const QStringList args = QApplication::arguments();
    if (args.size() > 1 && QFileInfo(args.at(1)).isFile())
        w.importFile(args.at(1));

    return app.exec();
}
