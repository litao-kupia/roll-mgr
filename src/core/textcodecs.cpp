#include "textcodecs.h"

#include <QTextCodec>

namespace TextCodecs {

static bool isValidUtf8(const QByteArray &b)
{
    const unsigned char *p = reinterpret_cast<const unsigned char *>(b.constData());
    const int n = b.size();
    int i = 0;
    while (i < n) {
        const unsigned char c = p[i];
        int extra;
        if (c < 0x80)
            extra = 0;
        else if ((c & 0xE0) == 0xC0 && c >= 0xC2)
            extra = 1;
        else if ((c & 0xF0) == 0xE0)
            extra = 2;
        else if ((c & 0xF8) == 0xF0 && c <= 0xF4)
            extra = 3;
        else
            return false;
        if (i + extra >= n && extra > 0) {
            // truncated sequence at end of buffer
            return false;
        }
        for (int k = 1; k <= extra; ++k)
            if ((p[i + k] & 0xC0) != 0x80)
                return false;
        i += extra + 1;
    }
    return true;
}

QString decode(const QByteArray &bytes, const QString &encoding, QString *usedEncoding)
{
    QString enc = encoding.trimmed();
    if (enc.compare(QLatin1String("auto"), Qt::CaseInsensitive) == 0)
        enc.clear();

    if (!enc.isEmpty()) {
        QTextCodec *codec = QTextCodec::codecForName(enc.toLatin1());
        if (codec) {
            if (usedEncoding)
                *usedEncoding = QString::fromLatin1(codec->name());
            QByteArray b = bytes;
            if (b.startsWith("\xEF\xBB\xBF"))
                b.remove(0, 3);
            return codec->toUnicode(b);
        }
    }

    if (bytes.startsWith("\xEF\xBB\xBF")) {
        if (usedEncoding)
            *usedEncoding = QStringLiteral("UTF-8");
        return QString::fromUtf8(bytes.constData() + 3, bytes.size() - 3);
    }
    if (bytes.startsWith("\xFF\xFE") || bytes.startsWith("\xFE\xFF")) {
        QTextCodec *codec = QTextCodec::codecForName("UTF-16");
        if (usedEncoding)
            *usedEncoding = QStringLiteral("UTF-16");
        return codec ? codec->toUnicode(bytes) : QString();
    }
    if (isValidUtf8(bytes)) {
        if (usedEncoding)
            *usedEncoding = QStringLiteral("UTF-8");
        return QString::fromUtf8(bytes);
    }
    QTextCodec *gb = QTextCodec::codecForName("GB18030");
    if (gb) {
        QTextCodec::ConverterState state;
        const QString s = gb->toUnicode(bytes.constData(), bytes.size(), &state);
        if (state.invalidChars == 0) {
            if (usedEncoding)
                *usedEncoding = QStringLiteral("GB18030");
            return s;
        }
    }
    QTextCodec *loc = QTextCodec::codecForLocale();
    if (usedEncoding)
        *usedEncoding = QString::fromLatin1(loc->name());
    return loc->toUnicode(bytes);
}

QStringList availableEncodings()
{
    QStringList out;
    out << QStringLiteral("auto") << QStringLiteral("UTF-8") << QStringLiteral("GB18030")
        << QStringLiteral("Big5") << QStringLiteral("UTF-16") << QStringLiteral("windows-1252")
        << QStringLiteral("System");
    return out;
}

} // namespace TextCodecs
