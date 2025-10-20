# RemoteControlSystem_V2.pro
# 远程控制系统 V2 主项目文件

QT += core gui widgets qml quick quickcontrols2 network serialport sql concurrent

CONFIG += c++17

TARGET = RemoteControlSystem_V2
TEMPLATE = app

# 版本信息
VERSION = 2.0.0
QMAKE_TARGET_COMPANY = "RCS Development Team"
QMAKE_TARGET_PRODUCT = "Remote Control System V2"
QMAKE_TARGET_DESCRIPTION = "四分裂间隔棒安装机器人远程遥控系统"
QMAKE_TARGET_COPYRIGHT = "Copyright (C) 2024"

# 编译配置
CONFIG(debug, debug|release) {
    DEFINES += QT_QML_DEBUG
    TARGET = $$TARGET"_debug"
    DESTDIR = $$PWD/build/debug/bin
    OBJECTS_DIR = $$PWD/build/debug/obj
    MOC_DIR = $$PWD/build/debug/moc
    RCC_DIR = $$PWD/build/debug/rcc
    UI_DIR = $$PWD/build/debug/ui
} else {
    DEFINES += QT_NO_DEBUG_OUTPUT
    DESTDIR = $$PWD/build/release/bin
    OBJECTS_DIR = $$PWD/build/release/obj
    MOC_DIR = $$PWD/build/release/moc
    RCC_DIR = $$PWD/build/release/rcc
    UI_DIR = $$PWD/build/release/ui
}

# 包含路径
INCLUDEPATH += \
    $$PWD/src \
    $$PWD/src/common \
    $$PWD/src/core \
    $$PWD/src/application \
    $$PWD/src/services \
    $$PWD/src/viewmodels \
    $$PWD/src/infrastructure

# 源文件
SOURCES += \
    $$PWD/src/main.cpp \
    # 核心架构
    $$PWD/src/core/container/ServiceContainer.cpp \
    $$PWD/src/core/state/StateStore.cpp \
    $$PWD/src/core/command/CommandBus.cpp \
    $$PWD/src/core/event/EventBus.cpp \
    $$PWD/src/core/query/QueryBus.cpp \
    $$PWD/src/core/CoreArchitecture.cpp \
    # 应用层
    $$PWD/src/application/ApplicationBootstrap.cpp \
    $$PWD/src/application/config/ApplicationConfig.cpp \
    $$PWD/src/application/config/ConfigurationManager.cpp \
    $$PWD/src/application/log/LogFormatter.cpp \
    $$PWD/src/application/log/LogManager.cpp \
    $$PWD/src/application/error/ErrorCode.cpp \
    $$PWD/src/application/error/ErrorHandler.cpp \
    $$PWD/src/application/error/ErrorManager.cpp \
    $$PWD/src/application/security/SecurityPolicy.cpp \
    $$PWD/src/application/security/AccessControl.cpp \
    $$PWD/src/application/security/SecurityManager.cpp

# 头文件
HEADERS += \
    # 核心架构
    $$PWD/src/core/container/ServiceContainer.h \
    $$PWD/src/core/state/StateStore.h \
    $$PWD/src/core/command/CommandBus.h \
    $$PWD/src/core/event/EventBus.h \
    $$PWD/src/core/query/QueryBus.h \
    $$PWD/src/core/CoreArchitecture.h \
    # 应用层
    $$PWD/src/application/ApplicationBootstrap.h \
    $$PWD/src/application/config/ApplicationConfig.h \
    $$PWD/src/application/config/ConfigurationManager.h \
    $$PWD/src/application/config/DefaultConfigs.h \
    $$PWD/src/application/log/LogLevel.h \
    $$PWD/src/application/log/LogFormatter.h \
    $$PWD/src/application/log/LogManager.h \
    $$PWD/src/application/error/ErrorCode.h \
    $$PWD/src/application/error/ErrorHandler.h \
    $$PWD/src/application/error/ErrorManager.h \
    $$PWD/src/application/security/SecurityPolicy.h \
    $$PWD/src/application/security/AccessControl.h \
    $$PWD/src/application/security/SecurityManager.h \
    # 通用类型和接口
    $$PWD/src/common/types/CoreTypes.h \
    $$PWD/src/common/interfaces/IService.h \
    $$PWD/src/common/interfaces/IStateStore.h \
    $$PWD/src/common/interfaces/ICommand.h \
    $$PWD/src/common/interfaces/IEvent.h \
    $$PWD/src/common/interfaces/IQuery.h

# 资源文件
RESOURCES += \
    $$PWD/resources/qml.qrc

# 编译定义
DEFINES += \
    QT_DEPRECATED_WARNINGS \
    QT_DISABLE_DEPRECATED_BEFORE=0x060000

# 平台特定配置
win32 {
    CONFIG += console
    RC_ICONS = $$PWD/resources/icons/app.ico
}

unix:!macx {
    # Linux配置
    target.path = /usr/local/bin
    INSTALLS += target
}

macx {
    # macOS配置
    ICON = $$PWD/resources/icons/app.icns
}

# 输出信息
message("项目名称: $$TARGET")
message("Qt版本: $$QT_VERSION")
message("编译器: $$QMAKE_CXX")
message("目标目录: $$DESTDIR")
