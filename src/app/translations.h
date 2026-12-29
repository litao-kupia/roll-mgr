#ifndef ROLLMGR_TRANSLATIONS_H
#define ROLLMGR_TRANSLATIONS_H

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

// Language handling. English is built in; other languages are Qt .qm files named
// rollmgr_<code>.qm in a "translations" folder next to the program (or in the data folder).
// Dropping a new .qm file there makes the language selectable - no rebuild needed.
namespace Translations {

QStringList searchDirs(const QString &dataDir);
// (code, display name) pairs, English first.
QList<QPair<QString, QString> > available(const QString &dataDir);
// Install translators for the language; returns false if its file was not found.
bool install(const QString &code, const QString &dataDir);

} // namespace Translations

#endif
