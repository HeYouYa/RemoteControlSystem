QT += core serialport
QT -= gui

CONFIG += c++17 console
CONFIG -= app_bundle

TARGET = protocol_debug_tool

SOURCES += \
    protocol_debug_tool.cpp \
    ../src/infrastructure/serialport/MessageProtocol.cpp

HEADERS += \
    ../src/infrastructure/serialport/MessageProtocol.h

INCLUDEPATH += .. ../src

DEFINES += QT_DEPRECATED_WARNINGS

