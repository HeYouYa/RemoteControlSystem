QT += core network
QT -= gui

CONFIG += c++17 console
CONFIG -= app_bundle

TARGET = ai_tracking_protocol_test

# 源文件
SOURCES += \
    ai_tracking_protocol_test.cpp \
    ../src/domain/devices/ai/codecs/AITrackingCodec.cpp \
    ../src/infrastructure/protocols/MessageProtocol.cpp

# 头文件
HEADERS += \
    ../src/domain/devices/ai/codecs/AITrackingCodec.h \
    ../src/common/types/AITrackingTypes.h \
    ../src/infrastructure/protocols/MessageProtocol.h

# 包含路径
INCLUDEPATH += \
    ../src \
    ../src/common \
    ../src/domain \
    ../src/infrastructure

# 输出目录
DESTDIR = $$PWD

# 默认部署规则
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
