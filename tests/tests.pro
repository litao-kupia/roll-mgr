QT += testlib
QT -= widgets
CONFIG += console testcase
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_core
include(../common.pri)
include(../src/core/core.pri)
SOURCES += tst_core.cpp
