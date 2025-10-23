QT += core
QT -= gui

CONFIG += c++17 console
CONFIG -= app_bundle

TARGET = endianness_checker

SOURCES += \
    endianness_checker.cpp \
    ../src/infrastructure/serialport/MessageProtocol.cpp

HEADERS += \
    ../src/infrastructure/serialport/MessageProtocol.h

INCLUDEPATH += .. ../src

DEFINES += QT_DEPRECATED_WARNINGS

