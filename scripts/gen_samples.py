#!/usr/bin/env python3
"""Generate synthetic sample/test files (no real people).

Requires: openpyxl, xlwt   (pip install openpyxl xlwt)
Writes samples/ (for trying the app) and tests/data/ (unit-test fixtures).
"""
import csv
import datetime as dt
import os
import random

import openpyxl
import xlwt

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAMPLES = os.path.join(ROOT, "samples")
TESTDATA = os.path.join(ROOT, "tests", "data")

PEOPLE = [
    ("Alice Chen", "Engineer", "R&D"),
    ("Brian Liu", "Senior Engineer", "R&D"),
    ("Carol Wang", "QA Lead", "R&D"),
    ("David Zhou", "Accountant", "Finance"),
    ("Emma Sun", "Finance Manager", "Finance"),
    ("Frank Wu", "Sales Rep", "Sales"),
    ("Grace Lin", "Sales Manager", "Sales"),
    ("Henry Zhao", "Technician", "Operations"),
    ("\u5f20\u4f1f", "\u5de5\u7a0b\u5e08", "\u7814\u53d1\u90e8"),          # Zhang Wei, engineer, R&D dept
    ("\u738b\u82b3", "\u4f1a\u8ba1", "\u8d22\u52a1\u90e8"),                # Wang Fang, accountant, finance
    ("\u674e\u5a1c", "\u9500\u552e\u4ee3\u8868", "\u9500\u552e\u90e8"),    # Li Na, sales rep, sales
    ("\u5218\u6d0b", "\u6280\u672f\u5458", "\u751f\u4ea7\u90e8"),          # Liu Yang, technician, production
    ("\u9648\u9759", "\u4eba\u4e8b\u4e13\u5458", "\u4eba\u4e8b\u90e8"),    # Chen Jing, HR specialist, HR
    ("\u8d75\u78ca", "\u90e8\u95e8\u7ecf\u7406", "\u751f\u4ea7\u90e8"),    # Zhao Lei, manager, production
]


def gen_events(year=2026, month=12, days=28, seed=7):
    rnd = random.Random(seed)
    events = []
    for day in range(1, days + 1):
        d = dt.date(year, month, day)
        if d.weekday() == 6:  # Sunday off
            continue
        for name, title, dept in PEOPLE:
            r = rnd.random()
            if r < 0.06:
                continue  # absent
            if r < 0.20:
                minutes = rnd.randint(1, 45)        # late
                t = dt.datetime.combine(d, dt.time(9, 0)) + dt.timedelta(minutes=minutes, seconds=rnd.randint(0, 59))
            else:
                t = dt.datetime.combine(d, dt.time(8, 15)) + dt.timedelta(seconds=rnd.randint(0, 44 * 60))
            events.append((name, title, dept, t))
            if rnd.random() < 0.3:  # second pass through the camera
                events.append((name, title, dept, t + dt.timedelta(minutes=rnd.randint(1, 240))))
    events.sort(key=lambda e: e[3])
    return events


def fmt(t):
    return t.strftime("%Y%m%d %H:%M:%S")


def samples():
    os.makedirs(SAMPLES, exist_ok=True)
    ev = gen_events()
    rnd = random.Random(1)
    # xlsx, English headers + extra columns
    wb = openpyxl.Workbook()
    ws = wb.active
    ws.title = "Checkins"
    ws.append(["Name", "Title", "Department", "Timestamp", "Device", "Similarity"])
    for name, title, dept, t in ev:
        ws.append([name, title, dept, fmt(t), "Gate-%d" % rnd.randint(1, 3), round(rnd.uniform(0.86, 0.99), 2)])
    wb.save(os.path.join(SAMPLES, "checkins_sample.xlsx"))

    # xls, Chinese headers
    book = xlwt.Workbook(encoding="utf-8")
    sh = book.add_sheet("Sheet1")
    headers = ["\u59d3\u540d", "\u804c\u4f4d", "\u90e8\u95e8", "\u65f6\u95f4", "\u8bbe\u5907"]  # name title dept time device
    for c, h in enumerate(headers):
        sh.write(0, c, h)
    for r, (name, title, dept, t) in enumerate(ev, start=1):
        sh.write(r, 0, name)
        sh.write(r, 1, title)
        sh.write(r, 2, dept)
        sh.write(r, 3, fmt(t))
        sh.write(r, 4, "Gate-%d" % (r % 3 + 1))
    book.save(os.path.join(SAMPLES, "checkins_sample.xls"))

    # csv, mixed headers, UTF-8 with BOM
    with open(os.path.join(SAMPLES, "checkins_sample.csv"), "w", encoding="utf-8-sig", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Name", "\u804c\u4f4d", "Department", "\u6253\u5361\u65f6\u95f4"])  # name, title, dept, check-in time
        for name, title, dept, t in ev:
            w.writerow([name, title, dept, fmt(t)])


def testdata():
    os.makedirs(TESTDATA, exist_ok=True)
    # xlsx with real date cells, numbers, two sheets
    wb = openpyxl.Workbook()
    ws = wb.active
    ws.title = "Data"
    ws.append(["Name", "Title", "Department", "Timestamp", "Badge"])
    ws.append(["Alice Chen", "Engineer", "R&D", dt.datetime(2026, 12, 1, 8, 55, 12), 1001])
    ws.append(["\u5f20\u4f1f", "\u5de5\u7a0b\u5e08", "\u7814\u53d1\u90e8", dt.datetime(2026, 12, 1, 9, 5, 0), 1002])
    ws.append(["Brian Liu", None, "R&D", "20261201 09:00:00", 1003.5])
    ws["D2"].number_format = "yyyy-mm-dd hh:mm:ss"
    ws["D3"].number_format = "yyyy/m/d h:mm"
    ws2 = wb.create_sheet("Other")
    ws2["B3"] = "x"
    wb.save(os.path.join(TESTDATA, "openpyxl.xlsx"))

    # xls (BIFF8): dates, numbers, Chinese, many unique strings to force SST CONTINUE records
    book = xlwt.Workbook(encoding="utf-8")
    sh = book.add_sheet("\u8003\u52e4")  # "attendance"
    for c, h in enumerate(["\u59d3\u540d", "\u804c\u4f4d", "\u90e8\u95e8", "\u65f6\u95f4", "\u5de5\u53f7"]):
        sh.write(0, c, h)
    datefmt = xlwt.easyxf(num_format_str="yyyy-mm-dd hh:mm:ss")
    sh.write(1, 0, "\u738b\u82b3")
    sh.write(1, 1, "\u4f1a\u8ba1")
    sh.write(1, 2, "\u8d22\u52a1\u90e8")
    sh.write(1, 3, dt.datetime(2026, 12, 2, 8, 59, 59), datefmt)
    sh.write(1, 4, 2001)
    sh.write(2, 0, "Emma Sun")
    sh.write(2, 1, "Finance Manager")
    sh.write(2, 2, "Finance")
    sh.write(2, 3, "20261202 09:01:00")
    sh.write(2, 4, 2002.25)
    for i in range(3000):
        # long mixed strings (> 8 KB of SST data in total)
        sh.write(3 + i, 0, "Person %04d \u4eba\u5458%04d" % (i, i))
        sh.write(3 + i, 3, "20261203 08:%02d:00" % (i % 60))
    sh2 = book.add_sheet("Second")
    sh2.write(0, 0, "only")
    book.save(os.path.join(TESTDATA, "xlwt.xls"))

    # GB18030 csv with quotes and embedded comma/newline
    with open(os.path.join(TESTDATA, "gb18030.csv"), "w", encoding="gb18030", newline="") as f:
        f.write("\u59d3\u540d,\u90e8\u95e8,\u65f6\u95f4,\u5907\u6ce8\r\n")
        f.write("\u5f20\u4f1f,\u7814\u53d1\u90e8,20261204 08:30:00,\"a, \"\"quoted\"\"\nnote\"\r\n")
        f.write("\u674e\u5a1c,\u9500\u552e\u90e8,2026-12-04 09:10:00,\r\n")

    # HTML table saved as .xls
    with open(os.path.join(TESTDATA, "html_table.xls"), "w", encoding="utf-8") as f:
        f.write("<html><head><meta charset=\"utf-8\"></head><body><table border=1>"
                "<tr><th>Name</th><th>Department</th><th>Time</th></tr>"
                "<tr><td>Frank &amp; Co</td><td>Sales</td><td>2026/12/05 08:45:00</td></tr>"
                "<tr><td>\u5218\u6d0b</td><td>\u751f\u4ea7\u90e8</td><td>2026/12/05 09:30:00</td></tr>"
                "</table></body></html>")

    # XML Spreadsheet 2003 saved as .xls
    with open(os.path.join(TESTDATA, "xml2003.xls"), "w", encoding="utf-8") as f:
        f.write('<?xml version="1.0"?>\n<?mso-application progid="Excel.Sheet"?>\n'
                '<Workbook xmlns="urn:schemas-microsoft-com:office:spreadsheet" '
                'xmlns:ss="urn:schemas-microsoft-com:office:spreadsheet">'
                '<Worksheet ss:Name="Records"><Table>'
                '<Row><Cell><Data ss:Type="String">Name</Data></Cell><Cell><Data ss:Type="String">Timestamp</Data></Cell></Row>'
                '<Row><Cell><Data ss:Type="String">Grace Lin</Data></Cell>'
                '<Cell><Data ss:Type="DateTime">2026-12-06T08:50:00.000</Data></Cell></Row>'
                '<Row><Cell ss:Index="2"><Data ss:Type="Number">3.5</Data></Cell></Row>'
                '</Table></Worksheet></Workbook>')


if __name__ == "__main__":
    samples()
    testdata()
    print("samples and test data written")
