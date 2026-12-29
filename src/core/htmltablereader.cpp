#include "htmltablereader.h"
#include "textcodecs.h"

#include <QCoreApplication>
#include <QRegularExpression>

namespace HtmlTableReader {

bool looksLikeHtml(const QByteArray &head)
{
    const QByteArray h = head.left(4096).toLower();
    return h.contains("<table") || h.contains("<html");
}

static QString decodeEntities(QString s)
{
    s.replace(QRegularExpression(QStringLiteral("<br\\s*/?>"), QRegularExpression::CaseInsensitiveOption),
              QStringLiteral(" "));
    s.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    if (s.contains(QLatin1Char('&'))) {
        static const QRegularExpression ent(QStringLiteral("&(#[0-9]+|#[xX][0-9a-fA-F]+|[a-zA-Z]+);"));
        QString out;
        int last = 0;
        QRegularExpressionMatchIterator it = ent.globalMatch(s);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            out += s.mid(last, m.capturedStart() - last);
            const QString e = m.captured(1);
            QString rep;
            if (e.startsWith(QLatin1String("#x")) || e.startsWith(QLatin1String("#X"))) {
                bool ok = false;
                const uint cp = e.mid(2).toUInt(&ok, 16);
                if (ok)
                    rep = QString::fromUcs4(&cp, 1);
            } else if (e.startsWith(QLatin1Char('#'))) {
                bool ok = false;
                const uint cp = e.mid(1).toUInt(&ok, 10);
                if (ok)
                    rep = QString::fromUcs4(&cp, 1);
            } else if (e == QLatin1String("amp")) {
                rep = QStringLiteral("&");
            } else if (e == QLatin1String("lt")) {
                rep = QStringLiteral("<");
            } else if (e == QLatin1String("gt")) {
                rep = QStringLiteral(">");
            } else if (e == QLatin1String("quot")) {
                rep = QStringLiteral("\"");
            } else if (e == QLatin1String("apos")) {
                rep = QStringLiteral("'");
            } else if (e == QLatin1String("nbsp")) {
                rep = QStringLiteral(" ");
            } else {
                rep = m.captured(0);
            }
            out += rep;
            last = m.capturedEnd();
        }
        out += s.mid(last);
        s = out;
    }
    s.replace(QChar(0x00A0), QLatin1Char(' '));
    return s.simplified();
}

bool read(const QByteArray &bytes, const ReadOptions &opts, QList<SheetData> *sheets, QString *error)
{
    QString encoding = opts.encoding;
    if (encoding.isEmpty() || encoding == QLatin1String("auto")) {
        // honour <meta charset=...>
        const QRegularExpression meta(QStringLiteral("charset\\s*=\\s*[\"']?([A-Za-z0-9_\\-]+)"),
                                      QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch m = meta.match(QString::fromLatin1(bytes.left(4096)));
        if (m.hasMatch())
            encoding = m.captured(1);
    }
    const QString html = TextCodecs::decode(bytes, encoding);

    const QRegularExpression tableRe(QStringLiteral("<table\\b[^>]*>(.*?)</table>"),
                                     QRegularExpression::CaseInsensitiveOption
                                             | QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpression rowRe(QStringLiteral("<tr\\b[^>]*>(.*?)(?=<tr\\b|</tr>|$)"),
                                   QRegularExpression::CaseInsensitiveOption
                                           | QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpression cellRe(QStringLiteral("<t([dh])\\b([^>]*)>(.*?)(?=<t[dh]\\b|</t[dh]>|</tr>|$)"),
                                    QRegularExpression::CaseInsensitiveOption
                                            | QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpression colspanRe(QStringLiteral("colspan\\s*=\\s*[\"']?(\\d+)"),
                                       QRegularExpression::CaseInsensitiveOption);

    sheets->clear();
    QRegularExpressionMatchIterator tables = tableRe.globalMatch(html);
    int n = 0;
    while (tables.hasNext()) {
        const QString body = tables.next().captured(1);
        SheetData sheet;
        sheet.name = QStringLiteral("Table%1").arg(++n);
        QRegularExpressionMatchIterator rows = rowRe.globalMatch(body);
        int r = 0;
        while (rows.hasNext()) {
            const QString rowHtml = rows.next().captured(1);
            QRegularExpressionMatchIterator cells = cellRe.globalMatch(rowHtml);
            int c = 0;
            bool any = false;
            while (cells.hasNext()) {
                const QRegularExpressionMatch cm = cells.next();
                const QString text = decodeEntities(cm.captured(3));
                if (!text.isEmpty())
                    sheet.setCell(r, c, text);
                any = true;
                int span = 1;
                const QRegularExpressionMatch sm = colspanRe.match(cm.captured(2));
                if (sm.hasMatch())
                    span = qBound(1, sm.captured(1).toInt(), 256);
                c += span;
            }
            if (any)
                ++r;
        }
        sheet.trim();
        if (!sheet.rows.isEmpty())
            sheets->append(sheet);
    }
    if (sheets->isEmpty()) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "No table was found in the file.");
        return false;
    }
    return true;
}

} // namespace HtmlTableReader
