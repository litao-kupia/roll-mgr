QT += core gui widgets sql
TEMPLATE = app
TARGET = roll-mgr
include(../../common.pri)
include(../core/core.pri)

DESTDIR = $$OUT_PWD/../../bin

HEADERS += \
    appcontext.h \
    gridmodel.h \
    uiutil.h \
    periodselector.h \
    recordspage.h \
    attendancepage.h \
    summarypage.h \
    employeespage.h \
    absencedialog.h \
    importdialog.h \
    exportdialog.h \
    settingsdialog.h \
    translations.h \
    mainwindow.h \
    version.h

SOURCES += \
    main.cpp \
    appcontext.cpp \
    gridmodel.cpp \
    uiutil.cpp \
    periodselector.cpp \
    recordspage.cpp \
    attendancepage.cpp \
    summarypage.cpp \
    employeespage.cpp \
    absencedialog.cpp \
    importdialog.cpp \
    exportdialog.cpp \
    settingsdialog.cpp \
    translations.cpp \
    mainwindow.cpp

RESOURCES += resources/app.qrc

# Translations: compiled to bin/translations/*.qm next to the executable.
TRANSLATIONS = \
    $$PWD/../../translations/rollmgr_zh_CN.ts

isEmpty(QMAKE_LRELEASE) {
    win32: QMAKE_LRELEASE = $$[QT_INSTALL_BINS]/lrelease.exe
    else: QMAKE_LRELEASE = $$[QT_INSTALL_BINS]/lrelease
    # some distributions only ship a suffixed name
    !exists($$QMAKE_LRELEASE) {
        win32: exists($$[QT_INSTALL_BINS]/lrelease-qt5.exe): QMAKE_LRELEASE = $$[QT_INSTALL_BINS]/lrelease-qt5.exe
        !win32: exists($$[QT_INSTALL_BINS]/lrelease-qt5): QMAKE_LRELEASE = $$[QT_INSTALL_BINS]/lrelease-qt5
    }
}
QM_DIR = $$DESTDIR/translations
mkpath($$QM_DIR)
lrelease.input = TRANSLATIONS
lrelease.output = $$QM_DIR/${QMAKE_FILE_BASE}.qm
lrelease.commands = $$shell_path($$QMAKE_LRELEASE) -silent ${QMAKE_FILE_IN} -qm ${QMAKE_FILE_OUT}
lrelease.CONFIG += no_link target_predeps
QMAKE_EXTRA_COMPILERS += lrelease

# Windows: icon and version information in the executable
win32 {
    RC_ICONS = resources/app.ico
    VERSION = 1.0.0.0
    QMAKE_TARGET_PRODUCT = "Roll Manager"
    QMAKE_TARGET_DESCRIPTION = "Roll Manager check-in management"
    QMAKE_TARGET_COPYRIGHT = "MIT License"
    CONFIG(release, debug|release): CONFIG -= console
}
