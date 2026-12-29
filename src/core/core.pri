# Core library (no QtWidgets dependency). QZipReader/QZipWriter come from QtGui private headers.
QT += core gui gui-private sql
INCLUDEPATH += $$PWD
HEADERS += \
    $$PWD/types.h \
    $$PWD/excelutil.h \
    $$PWD/sheetdata.h \
    $$PWD/xlsxreader.h \
    $$PWD/xlsreader.h \
    $$PWD/csvreader.h \
    $$PWD/htmltablereader.h \
    $$PWD/spreadsheetml.h \
    $$PWD/spreadsheetreader.h \
    $$PWD/xlsxwriter.h \
    $$PWD/csvwriter.h \
    $$PWD/importprofile.h \
    $$PWD/importer.h \
    $$PWD/database.h \
    $$PWD/attendance.h \
    $$PWD/reasons.h \
    $$PWD/appsettings.h \
    $$PWD/reportbuilder.h \
    $$PWD/textcodecs.h
SOURCES += \
    $$PWD/types.cpp \
    $$PWD/excelutil.cpp \
    $$PWD/xlsxreader.cpp \
    $$PWD/xlsreader.cpp \
    $$PWD/csvreader.cpp \
    $$PWD/htmltablereader.cpp \
    $$PWD/spreadsheetml.cpp \
    $$PWD/spreadsheetreader.cpp \
    $$PWD/xlsxwriter.cpp \
    $$PWD/csvwriter.cpp \
    $$PWD/importprofile.cpp \
    $$PWD/importer.cpp \
    $$PWD/database.cpp \
    $$PWD/attendance.cpp \
    $$PWD/reasons.cpp \
    $$PWD/appsettings.cpp \
    $$PWD/reportbuilder.cpp \
    $$PWD/textcodecs.cpp
