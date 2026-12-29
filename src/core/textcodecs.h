#ifndef ROLLMGR_TEXTCODECS_H
#define ROLLMGR_TEXTCODECS_H

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace TextCodecs {

// Decode raw text-file bytes. encoding empty or "auto": BOM, then strict UTF-8,
// then GB18030 (the usual encoding of Chinese Windows exports), then the system codec.
QString decode(const QByteArray &bytes, const QString &encoding, QString *usedEncoding = 0);

// Codec names offered in the UI ("auto" first).
QStringList availableEncodings();

} // namespace TextCodecs

#endif
