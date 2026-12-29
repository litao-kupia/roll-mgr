#include <QtTest>

#include "attendance.h"
#include "csvreader.h"
#include "database.h"
#include "excelutil.h"
#include "importer.h"
#include "importprofile.h"
#include "reportbuilder.h"
#include "spreadsheetreader.h"
#include "xlsxreader.h"
#include "xlsxwriter.h"

// UTF-8 helper so that this file stays ASCII-only.
static QString U(const char *utf8)
{
    return QString::fromUtf8(utf8);
}

class TestCore : public QObject
{
    Q_OBJECT

private slots:
    void excelSerial();
    void dateFormats();
    void columnNames();
    void csvParsing();
    void csvGb18030();
    void readXlsxFromOpenpyxl();
    void readXlsFromXlwt();
    void readHtmlDisguisedAsXls();
    void readXml2003();
    void timestampParsing();
    void headerDetection();
    void identityColumn();
    void importBuild();
    void importDateAndTimeColumns();
    void xlsxRoundTrip();
    void attendanceRules();
    void attendanceCompute();
    void recordStatuses();
    void periodBounds();
    void databaseInsertAndDedupe();
    void reportExport();
    void sampleFiles();

private:
    QString data(const char *name) { return QFINDTESTDATA(QString::fromLatin1("data/") + QLatin1String(name)); }
};

void TestCore::excelSerial()
{
    QCOMPARE(ExcelUtil::serialToDateTime(46022.0), QDateTime(QDate(2025, 12, 31), QTime(0, 0)));
    QCOMPARE(ExcelUtil::serialToDateTime(46023.375), QDateTime(QDate(2026, 1, 1), QTime(9, 0)));
    QCOMPARE(ExcelUtil::serialToDateTime(1.0), QDateTime(QDate(1900, 1, 1), QTime(0, 0)));
    QCOMPARE(ExcelUtil::serialToDateTime(61.0), QDateTime(QDate(1900, 3, 1), QTime(0, 0)));
    const QDateTime dt(QDate(2026, 12, 29), QTime(8, 31, 45));
    QCOMPARE(ExcelUtil::serialToDateTime(ExcelUtil::dateTimeToSerial(dt)), dt);
}

void TestCore::dateFormats()
{
    QVERIFY(ExcelUtil::isDateFormatCode(QStringLiteral("yyyy-mm-dd")));
    QVERIFY(ExcelUtil::isDateFormatCode(QStringLiteral("[h]:mm:ss")));
    QVERIFY(ExcelUtil::isDateFormatCode(QStringLiteral("[$-409]d-mmm-yy;@")));
    QVERIFY(!ExcelUtil::isDateFormatCode(QStringLiteral("0.00")));
    QVERIFY(!ExcelUtil::isDateFormatCode(QStringLiteral("#,##0;[Red]-#,##0")));
    QVERIFY(!ExcelUtil::isDateFormatCode(QStringLiteral("\"Days\" 0")));
    QVERIFY(!ExcelUtil::isDateFormatCode(QStringLiteral("General")));
    QVERIFY(ExcelUtil::isBuiltinDateFormat(14));
    QVERIFY(ExcelUtil::isBuiltinDateFormat(22));
    QVERIFY(!ExcelUtil::isBuiltinDateFormat(2));
}

void TestCore::columnNames()
{
    QCOMPARE(ExcelUtil::columnName(0), QStringLiteral("A"));
    QCOMPARE(ExcelUtil::columnName(25), QStringLiteral("Z"));
    QCOMPARE(ExcelUtil::columnName(26), QStringLiteral("AA"));
    QCOMPARE(ExcelUtil::columnName(701), QStringLiteral("ZZ"));
    QCOMPARE(ExcelUtil::columnIndex(QStringLiteral("AB12")), 27);
    QCOMPARE(ExcelUtil::rowIndex(QStringLiteral("AB12")), 11);
}

void TestCore::csvParsing()
{
    const SheetData s = CsvReader::parse(QStringLiteral("a,b,c\r\n1,\"x, \"\"y\"\"\",3\n\n4,5\n"));
    QCOMPARE(s.rows.size(), 4);
    QCOMPARE(s.cell(1, 1).toString(), QStringLiteral("x, \"y\""));
    QVERIFY(!s.cell(2, 0).isValid());
    QCOMPARE(s.cell(3, 1).toString(), QStringLiteral("5"));
    const SheetData t = CsvReader::parse(QStringLiteral("a;b\n1;2\n"));
    QCOMPARE(t.cell(1, 1).toString(), QStringLiteral("2"));
    const SheetData tab = CsvReader::parse(QStringLiteral("a\tb\n1\t2"));
    QCOMPARE(tab.cell(1, 1).toString(), QStringLiteral("2"));
}

void TestCore::csvGb18030()
{
    QList<SheetData> sheets;
    QString err;
    SpreadsheetReader::Format fmt;
    QVERIFY2(SpreadsheetReader::read(data("gb18030.csv"), ReadOptions(), &sheets, &err, &fmt), qPrintable(err));
    QCOMPARE(fmt, SpreadsheetReader::Csv);
    QCOMPARE(sheets.size(), 1);
    const SheetData &s = sheets.first();
    QCOMPARE(s.cell(0, 0).toString(), U("\xe5\xa7\x93\xe5\x90\x8d"));
    QCOMPARE(s.cell(1, 0).toString(), U("\xe5\xbc\xa0\xe4\xbc\x9f"));
    QCOMPARE(s.cell(1, 3).toString(), QStringLiteral("a, \"quoted\"\nnote"));
    QCOMPARE(s.rows.size(), 3);
}

void TestCore::readXlsxFromOpenpyxl()
{
    QList<SheetData> sheets;
    QString err;
    QVERIFY2(XlsxReader::read(data("openpyxl.xlsx"), &sheets, &err), qPrintable(err));
    QCOMPARE(sheets.size(), 2);
    QCOMPARE(sheets.at(0).name, QStringLiteral("Data"));
    const SheetData &s = sheets.at(0);
    QCOMPARE(s.cell(0, 3).toString(), QStringLiteral("Timestamp"));
    QCOMPARE(s.cell(1, 3).toDateTime(), QDateTime(QDate(2026, 12, 1), QTime(8, 55, 12)));
    QCOMPARE(s.cell(2, 0).toString(), U("\xe5\xbc\xa0\xe4\xbc\x9f"));
    QCOMPARE(s.cell(2, 3).toDateTime(), QDateTime(QDate(2026, 12, 1), QTime(9, 5, 0)));
    QCOMPARE(s.cell(3, 3).toString(), QStringLiteral("20261201 09:00:00"));
    QCOMPARE(s.cell(1, 4).toDouble(), 1001.0);
    QCOMPARE(s.cell(3, 4).toDouble(), 1003.5);
    QVERIFY(!s.cell(3, 1).isValid());
    QCOMPARE(sheets.at(1).cell(2, 1).toString(), QStringLiteral("x"));
}

void TestCore::readXlsFromXlwt()
{
    QList<SheetData> sheets;
    QString err;
    SpreadsheetReader::Format fmt;
    QVERIFY2(SpreadsheetReader::read(data("xlwt.xls"), ReadOptions(), &sheets, &err, &fmt), qPrintable(err));
    QCOMPARE(fmt, SpreadsheetReader::Xls);
    QCOMPARE(sheets.size(), 2);
    const SheetData &s = sheets.at(0);
    QCOMPARE(s.name, U("\xe8\x80\x83\xe5\x8b\xa4"));
    QCOMPARE(s.cell(0, 0).toString(), U("\xe5\xa7\x93\xe5\x90\x8d"));
    QCOMPARE(s.cell(1, 0).toString(), U("\xe7\x8e\x8b\xe8\x8a\xb3"));
    QCOMPARE(s.cell(1, 3).toDateTime(), QDateTime(QDate(2026, 12, 2), QTime(8, 59, 59)));
    QCOMPARE(s.cell(1, 4).toDouble(), 2001.0);
    QCOMPARE(s.cell(2, 4).toDouble(), 2002.25);
    QCOMPARE(s.cell(2, 3).toString(), QStringLiteral("20261202 09:01:00"));
    // strings well past the first SST CONTINUE boundary
    QCOMPARE(s.rows.size(), 3003);
    for (int i = 0; i < 3000; i += 137)
        QCOMPARE(s.cell(3 + i, 0).toString(),
                 QString(QStringLiteral("Person %1 ").arg(i, 4, 10, QLatin1Char('0')) + U("\xe4\xba\xba\xe5\x91\x98")
                         + QStringLiteral("%1").arg(i, 4, 10, QLatin1Char('0'))));
    QCOMPARE(s.cell(3002, 0).toString(), QString(QStringLiteral("Person 2999 ") + U("\xe4\xba\xba\xe5\x91\x98") + QStringLiteral("2999")));
    QCOMPARE(sheets.at(1).cell(0, 0).toString(), QStringLiteral("only"));
}

void TestCore::readHtmlDisguisedAsXls()
{
    QList<SheetData> sheets;
    QString err;
    SpreadsheetReader::Format fmt;
    QVERIFY2(SpreadsheetReader::read(data("html_table.xls"), ReadOptions(), &sheets, &err, &fmt), qPrintable(err));
    QCOMPARE(fmt, SpreadsheetReader::Html);
    const SheetData &s = sheets.first();
    QCOMPARE(s.cell(0, 2).toString(), QStringLiteral("Time"));
    QCOMPARE(s.cell(1, 0).toString(), QStringLiteral("Frank & Co"));
    QCOMPARE(s.cell(2, 0).toString(), U("\xe5\x88\x98\xe6\xb4\x8b"));
}

void TestCore::readXml2003()
{
    QList<SheetData> sheets;
    QString err;
    SpreadsheetReader::Format fmt;
    QVERIFY2(SpreadsheetReader::read(data("xml2003.xls"), ReadOptions(), &sheets, &err, &fmt), qPrintable(err));
    QCOMPARE(fmt, SpreadsheetReader::XmlSpreadsheet);
    const SheetData &s = sheets.first();
    QCOMPARE(s.name, QStringLiteral("Records"));
    QCOMPARE(s.cell(1, 1).toDateTime(), QDateTime(QDate(2026, 12, 6), QTime(8, 50)));
    QCOMPARE(s.cell(2, 1).toDouble(), 3.5);
}

void TestCore::timestampParsing()
{
    ImportProfile p;
    const QDateTime want(QDate(2026, 12, 29), QTime(8, 31, 5));
    QCOMPARE(p.parseTimestamp(QStringLiteral("20261229 08:31:05")), want);
    QCOMPARE(p.parseTimestamp(QStringLiteral(" 20261229  08:31:05 ")), want);
    QCOMPARE(p.parseTimestamp(QStringLiteral("2026-12-29 08:31:05")), want);
    QCOMPARE(p.parseTimestamp(QStringLiteral("2026/12/29 8:31:05")), want);
    QCOMPARE(p.parseTimestamp(QStringLiteral("2026-12-29T08:31:05.250")), want);
    QCOMPARE(p.parseTimestamp(QStringLiteral("20261229083105")), want);
    QCOMPARE(p.parseTimestamp(U("2026\xe5\xb9\xb4" "12\xe6\x9c\x88" "29\xe6\x97\xa5 8:31:05")), want);
    QCOMPARE(p.parseTimestamp(QVariant(want)), want);
    QCOMPARE(p.parseTimestamp(QVariant(ExcelUtil::dateTimeToSerial(want))), want);
    QVERIFY(!p.parseTimestamp(QStringLiteral("hello")).isValid());
    QVERIFY(!p.parseTimestamp(QStringLiteral("20261229")).isValid());
    QVERIFY(!p.parseTimestamp(QVariant()).isValid());
    QCOMPARE(p.parseTime(QStringLiteral("8:05")), QTime(8, 5));
    QCOMPARE(p.parseTime(QVariant(0.375)), QTime(9, 0));
    QCOMPARE(p.parseDate(QStringLiteral("20261229")), QDate(2026, 12, 29));
    QCOMPARE(p.parseDate(QVariant(20261229.0)), QDate(2026, 12, 29));
}

void TestCore::headerDetection()
{
    ImportProfile p;
    QStringList h;
    h << QStringLiteral(" Name ") << QStringLiteral("Job Title") << U("\xe9\x83\xa8\xe9\x97\xa8") // dept
      << U("\xe6\x89\x93\xe5\x8d\xa1\xe6\x97\xb6\xe9\x97\xb4")                                   // check-in time
      << QStringLiteral("Device");
    const QVector<int> c = p.detectColumns(h);
    QCOMPARE(c.at(ImportProfile::Name), 0);
    QCOMPARE(c.at(ImportProfile::Title), 1);
    QCOMPARE(c.at(ImportProfile::Department), 2);
    QCOMPARE(c.at(ImportProfile::Timestamp), 3);
    QCOMPARE(c.at(ImportProfile::Identity), -1);
    QCOMPARE(c.at(ImportProfile::Date), -1);

    QStringList h2;
    h2 << QStringLiteral("Date") << QStringLiteral("Clock") << QStringLiteral("Employee Name") << QStringLiteral("Dept.");
    const QVector<int> c2 = p.detectColumns(h2);
    QCOMPARE(c2.at(ImportProfile::Date), 0);
    QCOMPARE(c2.at(ImportProfile::Time), 1);
    QCOMPARE(c2.at(ImportProfile::Name), 2);
    QCOMPARE(c2.at(ImportProfile::Department), 3);
    QCOMPARE(c2.at(ImportProfile::Timestamp), -1);
}

void TestCore::identityColumn()
{
    ImportProfile p;
    p.setIdentityHeader(QStringLiteral("Badge No"));
    QStringList h;
    h << QStringLiteral("Name") << QStringLiteral("badge_no") << QStringLiteral("Time");
    const QVector<int> c = p.detectColumns(h);
    QCOMPARE(c.at(ImportProfile::Identity), 1);
    QCOMPARE(c.at(ImportProfile::Timestamp), 2);
}

void TestCore::importBuild()
{
    SheetData s = CsvReader::parse(QStringLiteral("Name,Department,Timestamp,Gate\n"
                                                  "Alice,R&D,20261201 08:55:00,G1\n"
                                                  ",R&D,20261201 08:56:00,G1\n"
                                                  "Bob,Sales,not a time,G2\n"
                                                  "\n"
                                                  "Carol,,20261201 09:10:00,\n"));
    ImportProfile p;
    const QVector<int> cols = p.detectColumns(Importer::headers(s, 0));
    QVERIFY(Importer::mappingIsComplete(cols));
    const ImportResultSet r = Importer::build(s, 0, cols, p);
    QCOMPARE(r.dataRows, 4);
    QCOMPARE(r.records.size(), 2);
    QCOMPARE(r.issues.size(), 2);
    QCOMPARE(r.issues.at(0).row, 3);
    QCOMPARE(r.issues.at(1).row, 4);
    QCOMPARE(r.records.at(0).key, QStringLiteral("Alice"));
    QCOMPARE(r.records.at(0).extraJson, QStringLiteral("{\"Gate\":\"G1\"}"));
    QCOMPARE(r.records.at(1).timestamp, QDateTime(QDate(2026, 12, 1), QTime(9, 10)));
    QVERIFY(r.records.at(1).extraJson.isEmpty());
}

void TestCore::importDateAndTimeColumns()
{
    SheetData s = CsvReader::parse(QStringLiteral("Name,Date,Time\nAlice,2026-12-01,8:55\n"));
    ImportProfile p;
    const QVector<int> cols = p.detectColumns(Importer::headers(s, 0));
    // "Time" matches the timestamp aliases; its values are times only, combined with Date
    const ImportResultSet r = Importer::build(s, 0, cols, p);
    QCOMPARE(r.records.size(), 1);
    QCOMPARE(r.records.at(0).timestamp, QDateTime(QDate(2026, 12, 1), QTime(8, 55)));
}

void TestCore::xlsxRoundTrip()
{
    QTemporaryDir dir;
    const QString path = dir.path() + QStringLiteral("/rt.xlsx");
    XlsxWriter w;
    const int sh = w.addSheet(QStringLiteral("Sum:mary/1"));
    w.setCell(sh, 0, 0, QStringLiteral("Header & <x>"), XlsxWriter::Header);
    w.setCell(sh, 1, 0, U("\xe5\xbc\xa0\xe4\xbc\x9f"));
    w.setCell(sh, 1, 1, 42);
    w.setCell(sh, 1, 2, QDateTime(QDate(2026, 12, 29), QTime(8, 30)));
    w.setCell(sh, 1, 3, true);
    w.setCell(sh, 30, 27, QStringLiteral(" padded "));
    w.setColumnWidth(sh, 0, 20);
    w.freezePanes(sh, 1, 1);
    w.setAutoFilter(sh, 0, 0, 1, 3);
    w.addSheet(QStringLiteral("Second"));
    QString err;
    QVERIFY2(w.save(path, &err), qPrintable(err));

    QList<SheetData> sheets;
    QVERIFY2(XlsxReader::read(path, &sheets, &err), qPrintable(err));
    QCOMPARE(sheets.size(), 2);
    QCOMPARE(sheets.at(0).name, QStringLiteral("Sum_mary_1"));
    const SheetData &s = sheets.at(0);
    QCOMPARE(s.cell(0, 0).toString(), QStringLiteral("Header & <x>"));
    QCOMPARE(s.cell(1, 0).toString(), U("\xe5\xbc\xa0\xe4\xbc\x9f"));
    QCOMPARE(s.cell(1, 1).toDouble(), 42.0);
    QCOMPARE(s.cell(1, 2).toDateTime(), QDateTime(QDate(2026, 12, 29), QTime(8, 30)));
    QCOMPARE(s.cell(1, 3).toBool(), true);
    QCOMPARE(s.cell(30, 27).toString(), QStringLiteral(" padded "));
}

void TestCore::attendanceRules()
{
    AttendanceRules r;
    r.threshold = QTime(9, 0);
    QVERIFY(!r.isLate(QTime(9, 0, 0)));
    QVERIFY(r.isLate(QTime(9, 0, 1)));
    QCOMPARE(r.lateMinutes(QTime(9, 0, 1)), 1);
    QCOMPARE(r.lateMinutes(QTime(9, 15, 0)), 15);
    r.graceMinutes = 5;
    QVERIFY(!r.isLate(QTime(9, 5, 0)));
    QCOMPARE(r.lateMinutes(QTime(9, 6, 0)), 6);
    QVERIFY(r.isWorkday(QDate(2026, 12, 26)));  // Saturday
    QVERIFY(!r.isWorkday(QDate(2026, 12, 27))); // Sunday
    r.holidays.insert(QDate(2026, 12, 25));
    QVERIFY(!r.isWorkday(QDate(2026, 12, 25)));
}

static CheckinRow row(const QString &key, const QDateTime &ts)
{
    CheckinRow r;
    r.key = key;
    r.name = key;
    r.timestamp = ts;
    return r;
}

void TestCore::attendanceCompute()
{
    AttendanceRules rules;
    rules.threshold = QTime(9, 0);
    QVector<Employee> emps;
    Employee a;
    a.key = a.name = QStringLiteral("Bob");
    emps << a;
    Employee b;
    b.key = b.name = QStringLiteral("Alice");
    b.startDate = QDate(2026, 12, 2);
    emps << b;
    Employee c;
    c.key = c.name = QStringLiteral("Zed");
    c.active = false;
    emps << c;

    QVector<CheckinRow> rows;
    rows << row(QStringLiteral("Bob"), QDateTime(QDate(2026, 12, 1), QTime(8, 50)))
         << row(QStringLiteral("Bob"), QDateTime(QDate(2026, 12, 1), QTime(12, 0)))
         << row(QStringLiteral("Bob"), QDateTime(QDate(2026, 12, 2), QTime(9, 20)))
         << row(QStringLiteral("Alice"), QDateTime(QDate(2026, 12, 2), QTime(8, 0)))
         << row(QStringLiteral("Bob"), QDateTime(QDate(2026, 12, 6), QTime(10, 0))) // Sunday
         << row(QStringLiteral("Guest"), QDateTime(QDate(2026, 12, 3), QTime(8, 0)));
    QHash<PersonDay, Absence> abs;
    Absence ab;
    ab.reason = QStringLiteral("@health");
    abs.insert(PersonDay(QStringLiteral("Bob"), QDate(2026, 12, 3)), ab);

    const QDateTime now(QDate(2026, 12, 5), QTime(8, 30)); // Saturday morning, before threshold
    const PeriodReport rep = Attendance::compute(emps, rows, abs, QDate(2026, 12, 1), QDate(2026, 12, 7), rules, now,
                                                 QStringList() << QStringLiteral("@health"));
    QCOMPARE(rep.dates.size(), 7);
    QCOMPARE(rep.workingDays, 6);
    QCOMPARE(rep.people.size(), 3); // Alice, Bob, Guest (Zed inactive, no check-ins)
    QCOMPARE(rep.people.at(0).person.name, QStringLiteral("Alice"));
    QCOMPARE(rep.people.at(1).person.name, QStringLiteral("Bob"));
    QCOMPARE(rep.people.at(2).person.name, QStringLiteral("Guest"));
    QVERIFY(!rep.people.at(2).registered);

    const PersonSummary &bob = rep.people.at(1);
    QCOMPARE(bob.days.at(0).status, DayStatus::Normal);
    QCOMPARE(bob.days.at(0).count, 2);
    QCOMPARE(bob.days.at(0).last, QTime(12, 0));
    QCOMPARE(bob.days.at(1).status, DayStatus::Late);
    QCOMPARE(bob.days.at(1).lateMinutes, 20);
    QCOMPARE(bob.days.at(2).status, DayStatus::Absent);
    QCOMPARE(bob.days.at(2).reason, QStringLiteral("@health"));
    QCOMPARE(bob.days.at(3).status, DayStatus::Absent);
    QCOMPARE(bob.days.at(4).status, DayStatus::Pending);
    QCOMPARE(bob.days.at(5).status, DayStatus::Normal); // Sunday check-in (after "now", but recorded)
    QVERIFY(bob.days.at(5).offDay);
    QCOMPARE(bob.days.at(6).status, DayStatus::Future);
    QCOMPARE(bob.workdays, 4);
    QCOMPARE(bob.present, 2);
    QCOMPARE(bob.normal, 1);
    QCOMPARE(bob.late, 1);
    QCOMPARE(bob.lateMinutes, 20);
    QCOMPARE(bob.absent, 2);
    QCOMPARE(bob.absentByReason.value(QStringLiteral("@health")), 1);
    QCOMPARE(bob.unspecified, 1);
    QCOMPARE(bob.offDayCheckins, 1);
    QCOMPARE(rep.reasonsUsed, QStringList() << QStringLiteral("@health"));

    const PersonSummary &alice = rep.people.at(0);
    QCOMPARE(alice.days.at(0).status, DayStatus::None); // before start date
    QCOMPARE(alice.days.at(1).status, DayStatus::Normal);
    QCOMPARE(alice.workdays, 3);
    QCOMPARE(alice.absent, 2);
}

void TestCore::recordStatuses()
{
    AttendanceRules rules;
    QVector<CheckinRow> rows;
    rows << row(QStringLiteral("A"), QDateTime(QDate(2026, 12, 1), QTime(9, 30)))
         << row(QStringLiteral("A"), QDateTime(QDate(2026, 12, 1), QTime(8, 30)))
         << row(QStringLiteral("B"), QDateTime(QDate(2026, 12, 1), QTime(9, 1)));
    QVector<int> late;
    const QVector<DayStatus> st = Attendance::recordStatuses(rows, rules, &late);
    QCOMPARE(st.at(0), DayStatus::None);
    QCOMPARE(st.at(1), DayStatus::Normal);
    QCOMPARE(st.at(2), DayStatus::Late);
    QCOMPARE(late.at(2), 1);
}

void TestCore::periodBounds()
{
    QDate f, t;
    Attendance::periodBounds(Attendance::Week, QDate(2026, 12, 31), &f, &t);
    QCOMPARE(f, QDate(2026, 12, 28));
    QCOMPARE(t, QDate(2027, 1, 3));
    Attendance::periodBounds(Attendance::Month, QDate(2026, 2, 10), &f, &t);
    QCOMPARE(f, QDate(2026, 2, 1));
    QCOMPARE(t, QDate(2026, 2, 28));
}

void TestCore::databaseInsertAndDedupe()
{
    QTemporaryDir dir;
    Database db;
    QString err;
    QVERIFY2(db.open(dir.path() + QStringLiteral("/t.db"), &err), qPrintable(err));
    QVector<CheckinRecord> recs;
    CheckinRecord r;
    r.key = r.name = QStringLiteral("Alice");
    r.department = QStringLiteral("R&D");
    r.timestamp = QDateTime(QDate(2026, 12, 2), QTime(8, 0));
    recs << r;
    r.timestamp = QDateTime(QDate(2026, 12, 1), QTime(8, 0));
    recs << r;
    recs << r; // duplicate within the batch
    Database::InsertResult res;
    QVERIFY(db.insertCheckins(recs, QStringLiteral("a.xlsx"), true, &res));
    QCOMPARE(res.inserted, 2);
    QCOMPARE(res.duplicates, 1);
    QCOMPARE(res.newEmployees, 1);
    QVERIFY(db.insertCheckins(recs, QStringLiteral("a.xlsx"), true, &res));
    QCOMPARE(res.inserted, 0);
    QCOMPARE(res.duplicates, 3);
    QCOMPARE(db.checkinCount(), 2);

    QVector<Employee> emps = db.employees();
    QCOMPARE(emps.size(), 1);
    QCOMPARE(emps.at(0).startDate, QDate(2026, 12, 1));

    // newer record refreshes the department
    CheckinRecord n = r;
    n.department = QStringLiteral("Sales");
    n.timestamp = QDateTime(QDate(2026, 12, 3), QTime(8, 0));
    QVERIFY(db.insertCheckins(QVector<CheckinRecord>() << n, QString(), true, &res));
    QCOMPARE(db.employees().at(0).department, QStringLiteral("Sales"));

    QCOMPARE(db.checkins(QDate(2026, 12, 2), QDate(2026, 12, 2)).size(), 1);
    QCOMPARE(db.checkins(QDate(), QDate()).size(), 3);
    QDate first, last;
    QVERIFY(db.dateRange(&first, &last));
    QCOMPARE(first, QDate(2026, 12, 1));
    QCOMPARE(last, QDate(2026, 12, 3));

    Absence a;
    a.reason = QStringLiteral("@family");
    a.note = QStringLiteral("note");
    QVERIFY(db.setAbsence(QStringLiteral("Alice"), QDate(2026, 12, 4), a));
    QCOMPARE(db.absences(QDate(2026, 12, 1), QDate(2026, 12, 31)).value(PersonDay(QStringLiteral("Alice"), QDate(2026, 12, 4))).note,
             QStringLiteral("note"));

    // rename identity moves the check-ins
    Employee e = db.employees().at(0);
    e.key = QStringLiteral("E001");
    QVERIFY2(db.saveEmployee(e, QStringLiteral("Alice")), qPrintable(db.lastError()));
    QCOMPARE(db.checkins(QDate(), QDate()).at(0).key, QStringLiteral("E001"));
    QCOMPARE(db.absences(QDate(), QDate()).size(), 1);

    QMap<QDate, QString> hol;
    hol.insert(QDate(2026, 12, 25), QStringLiteral("Xmas"));
    QVERIFY(db.setHolidays(hol));
    QCOMPARE(db.holidays().value(QDate(2026, 12, 25)), QStringLiteral("Xmas"));
    QCOMPARE(db.departments(), QStringList() << QStringLiteral("R&D") << QStringLiteral("Sales"));
}

void TestCore::reportExport()
{
    AttendanceRules rules;
    QVector<Employee> emps;
    Employee a;
    a.key = a.name = QStringLiteral("Bob");
    emps << a;
    QVector<CheckinRow> rows;
    rows << row(QStringLiteral("Bob"), QDateTime(QDate(2026, 12, 1), QTime(9, 10)));
    const PeriodReport rep = Attendance::compute(emps, rows, QHash<PersonDay, Absence>(), QDate(2026, 12, 1),
                                                 QDate(2026, 12, 2), rules, QDateTime(QDate(2026, 12, 3), QTime(12, 0)),
                                                 QStringList());
    QTemporaryDir dir;
    QString err;
    ReportOptions opt;
    opt.title = QStringLiteral("Report");
    const QString path = dir.path() + QStringLiteral("/r.xlsx");
    QVERIFY2(ReportBuilder::writeXlsx(path, rep, rows, rules, opt, &err), qPrintable(err));
    QList<SheetData> sheets;
    QVERIFY(XlsxReader::read(path, &sheets, &err));
    QCOMPARE(sheets.size(), 3);
    const SheetData &sum = sheets.at(0);
    QCOMPARE(sum.cell(3, 1).toString(), QStringLiteral("Name"));
    QCOMPARE(sum.cell(4, 1).toString(), QStringLiteral("Bob"));
    QCOMPARE(sum.cell(4, 4).toDouble(), 2.0);  // working days
    QCOMPARE(sum.cell(4, 7).toDouble(), 1.0);  // late
    QCOMPARE(sum.cell(4, 9).toDouble(), 1.0);  // absent
    QCOMPARE(sheets.at(1).cell(4, 3).toString(), QStringLiteral("09:10 (Late)"));
    QCOMPARE(sheets.at(1).cell(4, 4).toString(), QStringLiteral("Absent"));
    QCOMPARE(sheets.at(2).cell(1, 5).toString(), QStringLiteral("Late"));

    const QString csv = dir.path() + QStringLiteral("/r.csv");
    QVERIFY(ReportBuilder::writeCsv(csv, ReportBuilder::SummaryTable, rep, rows, rules, &err));
    QFile f(csv);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray bytes = f.readAll();
    QVERIFY(bytes.startsWith("\xEF\xBB\xBF"));
    QVERIFY(bytes.contains("Bob,,,2,1,0,1,10,1,1,0,50.0%"));
}

void TestCore::sampleFiles()
{
    const char *files[] = { "../samples/checkins_sample.xlsx", "../samples/checkins_sample.xls",
                            "../samples/checkins_sample.csv" };
    int counts[3] = { 0, 0, 0 };
    for (int i = 0; i < 3; ++i) {
        const QString path = QFINDTESTDATA(QString::fromLatin1(files[i]));
        QVERIFY2(!path.isEmpty(), files[i]);
        QList<SheetData> sheets;
        QString err;
        QVERIFY2(SpreadsheetReader::read(path, ReadOptions(), &sheets, &err), qPrintable(err));
        ImportProfile p;
        const QVector<int> cols = p.detectColumns(Importer::headers(sheets.first(), 0));
        QVERIFY2(Importer::mappingIsComplete(cols), files[i]);
        QVERIFY(cols.at(ImportProfile::Department) >= 0);
        QVERIFY(cols.at(ImportProfile::Title) >= 0);
        const ImportResultSet r = Importer::build(sheets.first(), 0, cols, p);
        QVERIFY2(r.issues.isEmpty(), files[i]);
        counts[i] = r.records.size();
        QVERIFY(counts[i] > 100);
    }
    QCOMPARE(counts[0], counts[1]);
    QCOMPARE(counts[0], counts[2]);
}

QTEST_GUILESS_MAIN(TestCore)
#include "tst_core.moc"
