#ifndef ROLLMGR_REASONS_H
#define ROLLMGR_REASONS_H

#include <QString>
#include <QStringList>

// Absence reasons. Built-in reasons are stored as codes ("@health") so that they
// display in the current language; custom reasons are stored as typed.
namespace Reasons {

QStringList builtinCodes();                 // @health @personal @family @other
bool isBuiltin(const QString &code);
QString display(const QString &code);       // translated text for built-ins
// Map display text back to a code (built-in display names in any loaded language -> code).
QString codeForText(const QString &text);

} // namespace Reasons

#endif
