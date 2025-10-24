QT += core testlib
QT -= gui

CONFIG += c++17 console testcase
CONFIG -= app_bundle

TARGET = protocol_regression_test

SOURCES += \
    protocol_regression_test.cpp \
    ../src/infrastructure/serialport/MessageProtocol.cpp

HEADERS += \
    ../src/infrastructure/serialport/MessageProtocol.h

INCLUDEPATH += .. ../src

DEFINES += QT_DEPRECATED_WARNINGS




