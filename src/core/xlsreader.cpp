#include "xlsreader.h"
#include "excelutil.h"

#include <QCoreApplication>
#include <QHash>

#include <cstring>

namespace XlsReader {

namespace {

inline quint16 u16(const QByteArray &b, int off)
{
    if (off < 0 || off + 2 > b.size())
        return 0;
    const uchar *p = reinterpret_cast<const uchar *>(b.constData()) + off;
    return quint16(p[0] | (p[1] << 8));
}

inline quint32 u32(const QByteArray &b, int off)
{
    if (off < 0 || off + 4 > b.size())
        return 0;
    const uchar *p = reinterpret_cast<const uchar *>(b.constData()) + off;
    return quint32(p[0]) | (quint32(p[1]) << 8) | (quint32(p[2]) << 16) | (quint32(p[3]) << 24);
}

inline double f64(const QByteArray &b, int off)
{
    if (off < 0 || off + 8 > b.size())
        return 0.0;
    quint64 v = 0;
    const uchar *p = reinterpret_cast<const uchar *>(b.constData()) + off;
    for (int i = 7; i >= 0; --i)
        v = (v << 8) | p[i];
    double d;
    std::memcpy(&d, &v, sizeof(d));
    return d;
}

double decodeRk(quint32 rk)
{
    double d;
    if (rk & 0x02) {
        d = double(qint32(rk) >> 2);
    } else {
        quint64 v = quint64(rk & 0xFFFFFFFCu) << 32;
        std::memcpy(&d, &v, sizeof(d));
    }
    if (rk & 0x01)
        d /= 100.0;
    return d;
}

const quint32 ENDOFCHAIN = 0xFFFFFFFEu;
const quint32 FREESECT = 0xFFFFFFFFu;

// Minimal OLE2 / Compound File Binary reader.
class CompoundFile
{
public:
    bool open(const QByteArray &data)
    {
        m_data = data;
        if (data.size() < 512 || !data.startsWith("\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1"))
            return false;
        const int sectorShift = u16(data, 0x1E);
        const int miniShift = u16(data, 0x20);
        if (sectorShift < 7 || sectorShift > 16 || miniShift < 2 || miniShift > sectorShift)
            return false;
        m_sectorSize = 1 << sectorShift;
        m_miniSize = 1 << miniShift;
        const quint32 numFat = u32(data, 0x2C);
        const quint32 firstDir = u32(data, 0x30);
        m_miniCutoff = u32(data, 0x38);
        const quint32 firstMiniFat = u32(data, 0x3C);
        const quint32 firstDifat = u32(data, 0x44);
        quint32 numDifat = u32(data, 0x48);

        QVector<quint32> fatSectors;
        for (int i = 0; i < 109 && quint32(fatSectors.size()) < numFat; ++i) {
            const quint32 s = u32(data, 0x4C + i * 4);
            if (s == FREESECT || s == ENDOFCHAIN)
                break;
            fatSectors.append(s);
        }
        quint32 difat = firstDifat;
        const int perDifat = m_sectorSize / 4 - 1;
        int guard = 0;
        while (numDifat > 0 && difat != ENDOFCHAIN && difat != FREESECT && guard++ < 100000) {
            const int off = sectorOffset(difat);
            if (off < 0)
                break;
            for (int i = 0; i < perDifat && quint32(fatSectors.size()) < numFat; ++i) {
                const quint32 s = u32(data, off + i * 4);
                if (s == FREESECT || s == ENDOFCHAIN)
                    continue;
                fatSectors.append(s);
            }
            difat = u32(data, off + perDifat * 4);
            --numDifat;
        }
        const int perSector = m_sectorSize / 4;
        m_fat.reserve(fatSectors.size() * perSector);
        for (int i = 0; i < fatSectors.size(); ++i) {
            const int off = sectorOffset(fatSectors.at(i));
            if (off < 0)
                return false;
            for (int k = 0; k < perSector; ++k)
                m_fat.append(u32(data, off + k * 4));
        }

        const QByteArray dir = readChain(firstDir, m_fat, false);
        for (int off = 0; off + 128 <= dir.size(); off += 128) {
            Entry e;
            const int nameLen = u16(dir, off + 64);
            const int chars = qBound(0, nameLen / 2 - 1, 31);
            QString name;
            for (int c = 0; c < chars; ++c)
                name += QChar(u16(dir, off + c * 2));
            e.name = name;
            e.type = uchar(dir.at(off + 66));
            e.start = u32(dir, off + 116);
            e.size = u32(dir, off + 120);
            m_entries.append(e);
        }
        if (m_entries.isEmpty())
            return false;
        // root entry holds the mini stream
        for (int i = 0; i < m_entries.size(); ++i) {
            if (m_entries.at(i).type == 5) {
                m_miniStream = readChain(m_entries.at(i).start, m_fat, false);
                break;
            }
        }
        const QByteArray mf = readChain(firstMiniFat, m_fat, false);
        for (int off = 0; off + 4 <= mf.size(); off += 4)
            m_miniFat.append(u32(mf, off));
        return true;
    }

    bool stream(const QString &name, QByteArray *out) const
    {
        for (int i = 0; i < m_entries.size(); ++i) {
            const Entry &e = m_entries.at(i);
            if (e.type != 2 || e.name.compare(name, Qt::CaseInsensitive) != 0)
                continue;
            QByteArray d;
            if (e.size < m_miniCutoff)
                d = readChain(e.start, m_miniFat, true);
            else
                d = readChain(e.start, m_fat, false);
            if (quint32(d.size()) > e.size)
                d.truncate(int(e.size));
            *out = d;
            return true;
        }
        return false;
    }

private:
    struct Entry
    {
        QString name;
        int type;
        quint32 start;
        quint32 size;
    };

    int sectorOffset(quint32 sector) const
    {
        const qint64 off = (qint64(sector) + 1) * m_sectorSize;
        if (off + m_sectorSize > m_data.size())
            return -1;
        return int(off);
    }

    QByteArray readChain(quint32 start, const QVector<quint32> &table, bool mini) const
    {
        QByteArray out;
        quint32 s = start;
        int guard = 0;
        const int unit = mini ? m_miniSize : m_sectorSize;
        while (s != ENDOFCHAIN && s != FREESECT && s < quint32(table.size()) && guard++ <= table.size()) {
            if (mini) {
                const qint64 off = qint64(s) * unit;
                if (off + unit > m_miniStream.size())
                    break;
                out.append(m_miniStream.constData() + off, unit);
            } else {
                const int off = sectorOffset(s);
                if (off < 0)
                    break;
                out.append(m_data.constData() + off, unit);
            }
            s = table.at(int(s));
        }
        return out;
    }

    QByteArray m_data;
    int m_sectorSize;
    int m_miniSize;
    quint32 m_miniCutoff;
    QVector<quint32> m_fat;
    QVector<quint32> m_miniFat;
    QByteArray m_miniStream;
    QVector<Entry> m_entries;
};

struct Record
{
    quint16 type;
    QByteArray data;
};

// Reads strings that may be split across CONTINUE records (SST).
class SegmentReader
{
public:
    explicit SegmentReader(const QList<QByteArray> &segs) : m_segs(segs), m_seg(0), m_pos(0) {}

    bool atEnd()
    {
        normalize();
        return m_seg >= m_segs.size();
    }
    quint8 byte()
    {
        normalize();
        if (m_seg >= m_segs.size())
            return 0;
        return quint8(m_segs.at(m_seg).at(m_pos++));
    }
    quint16 word()
    {
        const quint16 lo = byte();
        const quint16 hi = byte();
        return quint16(lo | (hi << 8));
    }
    quint32 dword()
    {
        const quint32 a = word();
        const quint32 b = word();
        return a | (b << 16);
    }
    void skip(qint64 n)
    {
        while (n > 0) {
            normalize();
            if (m_seg >= m_segs.size())
                return;
            const int avail = m_segs.at(m_seg).size() - m_pos;
            const int take = int(qMin<qint64>(avail, n));
            m_pos += take;
            n -= take;
        }
    }
    // Characters of a unicode string; a CONTINUE boundary inside the character data
    // starts with a fresh option byte telling whether the rest is compressed.
    QString chars(int count, bool wide)
    {
        QString s;
        s.reserve(count);
        while (count > 0) {
            if (m_seg >= m_segs.size())
                break;
            if (m_pos >= m_segs.at(m_seg).size()) {
                ++m_seg;
                m_pos = 0;
                if (m_seg >= m_segs.size())
                    break;
                wide = (quint8(m_segs.at(m_seg).at(m_pos++)) & 0x01) != 0;
                continue;
            }
            const QByteArray &seg = m_segs.at(m_seg);
            if (wide) {
                if (m_pos + 1 >= seg.size()) {
                    m_pos = seg.size();
                    continue;
                }
                s += QChar(quint16(quint8(seg.at(m_pos)) | (quint8(seg.at(m_pos + 1)) << 8)));
                m_pos += 2;
            } else {
                s += QChar(quint8(seg.at(m_pos)));
                m_pos += 1;
            }
            --count;
        }
        return s;
    }

private:
    void normalize()
    {
        while (m_seg < m_segs.size() && m_pos >= m_segs.at(m_seg).size()) {
            ++m_seg;
            m_pos = 0;
        }
    }
    QList<QByteArray> m_segs;
    int m_seg;
    int m_pos;
};

QString readUnicodeString(SegmentReader &r, bool shortLen = false)
{
    const int cch = shortLen ? r.byte() : r.word();
    const quint8 flags = r.byte();
    int runs = 0;
    quint32 ext = 0;
    if (flags & 0x08)
        runs = r.word();
    if (flags & 0x04)
        ext = r.dword();
    const QString s = r.chars(cch, (flags & 0x01) != 0);
    r.skip(qint64(runs) * 4);
    r.skip(ext);
    return s;
}

// XLUnicodeString inside one record, starting at off.
QString recordString(const QByteArray &data, int off, bool shortLen = false)
{
    QList<QByteArray> segs;
    segs.append(data.mid(off));
    SegmentReader r(segs);
    return readUnicodeString(r, shortLen);
}

QList<Record> splitRecords(const QByteArray &stream, int start)
{
    QList<Record> out;
    int pos = start;
    while (pos + 4 <= stream.size()) {
        Record rec;
        rec.type = u16(stream, pos);
        const int len = u16(stream, pos + 2);
        if (pos + 4 + len > stream.size())
            break;
        rec.data = stream.mid(pos + 4, len);
        out.append(rec);
        pos += 4 + len;
        if (rec.type == 0x000A) // EOF
            break;
    }
    return out;
}

struct Globals
{
    Globals() : date1904(false) {}
    QStringList sst;
    QVector<bool> xfIsDate;
    bool date1904;
};

QVariant numberCell(double d, int xf, const Globals &g)
{
    if (xf >= 0 && xf < g.xfIsDate.size() && g.xfIsDate.at(xf)) {
        const QDateTime dt = ExcelUtil::serialToDateTime(d, g.date1904);
        if (dt.isValid())
            return dt;
    }
    return d;
}

void readWorksheet(const QByteArray &stream, int offset, const Globals &g, SheetData *sheet)
{
    const QList<Record> recs = splitRecords(stream, offset);
    int pendingStringRow = -1;
    int pendingStringCol = -1;
    for (int i = 0; i < recs.size(); ++i) {
        const Record &rec = recs.at(i);
        const QByteArray &d = rec.data;
        switch (rec.type) {
        case 0x00FD: { // LABELSST
            const quint32 idx = u32(d, 6);
            if (idx < quint32(g.sst.size()))
                sheet->setCell(u16(d, 0), u16(d, 2), g.sst.at(int(idx)));
            break;
        }
        case 0x0204: // LABEL
        case 0x00D6: // RSTRING
            sheet->setCell(u16(d, 0), u16(d, 2), recordString(d, 6));
            break;
        case 0x0203: // NUMBER
            sheet->setCell(u16(d, 0), u16(d, 2), numberCell(f64(d, 6), u16(d, 4), g));
            break;
        case 0x027E: // RK
            sheet->setCell(u16(d, 0), u16(d, 2), numberCell(decodeRk(u32(d, 6)), u16(d, 4), g));
            break;
        case 0x00BD: { // MULRK
            const int row = u16(d, 0);
            int col = u16(d, 2);
            for (int off = 4; off + 6 <= d.size() - 2; off += 6, ++col)
                sheet->setCell(row, col, numberCell(decodeRk(u32(d, off + 2)), u16(d, off), g));
            break;
        }
        case 0x0006: { // FORMULA
            const int row = u16(d, 0);
            const int col = u16(d, 2);
            if (d.size() >= 14 && u16(d, 12) == 0xFFFF) {
                const quint8 kind = quint8(d.at(6));
                if (kind == 0) { // string result follows in a STRING record
                    pendingStringRow = row;
                    pendingStringCol = col;
                } else if (kind == 1) {
                    sheet->setCell(row, col, bool(d.at(8)));
                }
            } else {
                sheet->setCell(row, col, numberCell(f64(d, 6), u16(d, 4), g));
            }
            break;
        }
        case 0x0207: // STRING
            if (pendingStringRow >= 0) {
                sheet->setCell(pendingStringRow, pendingStringCol, recordString(d, 0));
                pendingStringRow = -1;
            }
            break;
        case 0x0205: // BOOLERR
            if (d.size() >= 8 && d.at(7) == 0)
                sheet->setCell(u16(d, 0), u16(d, 2), bool(d.at(6)));
            break;
        default:
            break;
        }
    }
}

} // namespace

bool read(const QByteArray &fileData, QList<SheetData> *sheets, QString *error)
{
    CompoundFile cf;
    if (!cf.open(fileData)) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "The file is not a valid .xls workbook.");
        return false;
    }
    QByteArray wb;
    if (!cf.stream(QStringLiteral("Workbook"), &wb) && !cf.stream(QStringLiteral("Book"), &wb)) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "The .xls file contains no workbook stream.");
        return false;
    }
    const QList<Record> recs = splitRecords(wb, 0);
    if (recs.isEmpty() || recs.first().type != 0x0809) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "The file is not a valid .xls workbook.");
        return false;
    }
    if (u16(recs.first().data, 0) != 0x0600) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader",
                                                 "This .xls file uses the Excel 5.0/95 format, which is not supported. "
                                                 "Open it in Excel and save it as .xlsx.");
        return false;
    }

    Globals g;
    QHash<int, QString> formats;
    QVector<int> xfFormat;
    struct Bound
    {
        quint32 offset;
        QString name;
    };
    QList<Bound> bounds;

    for (int i = 0; i < recs.size(); ++i) {
        const Record &rec = recs.at(i);
        const QByteArray &d = rec.data;
        switch (rec.type) {
        case 0x002F: // FILEPASS
            if (error)
                *error = QCoreApplication::translate("SpreadsheetReader",
                                                     "The workbook is password protected. Remove the password and try again.");
            return false;
        case 0x0022: // DATEMODE
            g.date1904 = u16(d, 0) == 1;
            break;
        case 0x041E: // FORMAT
            formats.insert(u16(d, 0), recordString(d, 2));
            break;
        case 0x00E0: // XF
            xfFormat.append(u16(d, 2));
            break;
        case 0x0085: { // BOUNDSHEET
            Bound b;
            b.offset = u32(d, 0);
            const quint8 type = d.size() > 5 ? quint8(d.at(5)) : 0;
            b.name = recordString(d, 6, true);
            if (type == 0)
                bounds.append(b);
            break;
        }
        case 0x00FC: { // SST (+ CONTINUE)
            QList<QByteArray> segs;
            segs.append(d.mid(8));
            const quint32 unique = u32(d, 4);
            int j = i + 1;
            while (j < recs.size() && recs.at(j).type == 0x003C) {
                segs.append(recs.at(j).data);
                ++j;
            }
            SegmentReader r(segs);
            for (quint32 k = 0; k < unique && !r.atEnd(); ++k)
                g.sst.append(readUnicodeString(r));
            i = j - 1;
            break;
        }
        default:
            break;
        }
    }

    g.xfIsDate.resize(xfFormat.size());
    for (int i = 0; i < xfFormat.size(); ++i) {
        const int f = xfFormat.at(i);
        g.xfIsDate[i] = formats.contains(f) ? ExcelUtil::isDateFormatCode(formats.value(f)) : ExcelUtil::isBuiltinDateFormat(f);
    }

    sheets->clear();
    for (int i = 0; i < bounds.size(); ++i) {
        SheetData sheet;
        sheet.name = bounds.at(i).name;
        if (bounds.at(i).offset < quint32(wb.size()))
            readWorksheet(wb, int(bounds.at(i).offset), g, &sheet);
        sheet.trim();
        sheets->append(sheet);
    }
    if (sheets->isEmpty()) {
        if (error)
            *error = QCoreApplication::translate("SpreadsheetReader", "The workbook contains no worksheets.");
        return false;
    }
    return true;
}

} // namespace XlsReader
