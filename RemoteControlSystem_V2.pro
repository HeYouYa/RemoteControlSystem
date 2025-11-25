# RemoteControlSystem_V2.pro
# 远程控制系统 V2 主项目文件

QT += core gui widgets qml quick quickcontrols2 network serialport sql concurrent 3dcore 3drender 3dinput 3dextras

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
    $$PWD/src/application/security/SecurityManager.cpp \
    $$PWD/src/application/security/PermissionManager.cpp \
    # 服务层 - 通信服务
    $$PWD/src/services/communication/CommunicationService.cpp \
    $$PWD/src/services/communication/SerialConnectionInstance.cpp \
    $$PWD/src/services/communication/UdpConnectionInstance.cpp \
    # 服务层 - 设备服务
    $$PWD/src/services/device/MotorService.cpp \
    $$PWD/src/services/device/CylinderService.cpp \
    $$PWD/src/services/device/CameraService.cpp \
    $$PWD/src/services/device/workers/VideoDecoderWorker.cpp \
    $$PWD/src/services/device/workers/VideoEncoderTask.cpp \
    # 服务层 - 用户服务
    $$PWD/src/services/user/UserService.cpp \
    # 服务层 - 日志服务
    $$PWD/src/services/log/LogService.cpp \
    # 服务层 - 手柄服务
    $$PWD/src/services/input/JoystickService.cpp \
    # 基础设施层 - 串口
    $$PWD/src/infrastructure/serialport/SerialPortManager.cpp \
    $$PWD/src/infrastructure/serialport/MessageProtocol.cpp \
    # 基础设施层 - UDP
    $$PWD/src/infrastructure/udp/UdpManager.cpp \
    # 基础设施层 - 数据库
    $$PWD/src/infrastructure/database/UserRepository.cpp \
    $$PWD/src/infrastructure/database/LogRepository.cpp \
    $$PWD/src/infrastructure/database/DatabaseUtils.cpp \
    # 设备编解码器
    $$PWD/src/domain/devices/camera/codecs/CameraCodec.cpp \
    $$PWD/src/domain/devices/motor/codecs/MotorCodec.cpp \
    $$PWD/src/domain/devices/cylinder/codecs/CylinderCodec.cpp \
    # 处理器
    $$PWD/src/handlers/SerialCommandHandler.cpp \
    $$PWD/src/handlers/UdpCommandHandler.cpp \
    $$PWD/src/handlers/DeviceCommandHandler.cpp \
    # 视图模型层
    $$PWD/src/viewmodels/SerialTestViewModel.cpp \
    $$PWD/src/viewmodels/MotorTestViewModel.cpp \
    $$PWD/src/viewmodels/CylinderTestViewModel.cpp \
    $$PWD/src/viewmodels/CameraTestViewModel.cpp \
    $$PWD/src/viewmodels/DeviceConfigTestViewModel.cpp \
    $$PWD/src/viewmodels/LoginViewModel.cpp \
    $$PWD/src/viewmodels/UserManagementViewModel.cpp \
    $$PWD/src/viewmodels/LogViewModel.cpp \
    $$PWD/src/viewmodels/JoystickViewModel.cpp \
    $$PWD/src/viewmodels/UdpTestViewModel.cpp \
    $$PWD/src/viewmodels/SystemStateViewModel.cpp \
    $$PWD/src/viewmodels/ThreeDSceneAdapter.cpp \
    $$PWD/src/viewmodels/ThreeDViewModel.cpp \
    $$PWD/src/viewmodels/VideoImageProvider.cpp \
    $$PWD/src/viewmodels/OperationViewModel.cpp \
    $$PWD/src/viewmodels/AutoModeViewModel.cpp \
    $$PWD/src/infrastructure/input/JoystickHardware.cpp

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
    $$PWD/src/application/security/PermissionManager.h \
    # 通用类型和接口
    $$PWD/src/common/types/CoreTypes.h \
    # 基础类
    $$PWD/src/common/base/BaseCommand.h \
    $$PWD/src/common/base/BaseEvent.h \
    $$PWD/src/common/base/BaseQuery.h \
    # 接口定义
    $$PWD/src/common/interfaces/IService.h \
    $$PWD/src/common/interfaces/IStateStore.h \
    $$PWD/src/common/interfaces/ICommand.h \
    $$PWD/src/common/interfaces/IEvent.h \
    $$PWD/src/common/interfaces/IQuery.h \
    $$PWD/src/common/interfaces/IDeviceService.h \
    $$PWD/src/common/interfaces/ICommunicationService.h \
    $$PWD/src/common/interfaces/IUserService.h \
    # 服务层 - 通信服务
    $$PWD/src/services/communication/CommunicationService.h \
    $$PWD/src/services/communication/SerialConnectionInstance.h \
    $$PWD/src/services/communication/UdpConnectionInstance.h \
    # 服务层 - 设备服务
    $$PWD/src/services/device/MotorService.h \
    $$PWD/src/services/device/CylinderService.h \
    $$PWD/src/services/device/CameraService.h \
    $$PWD/src/services/device/workers/VideoDecoderWorker.h \
    $$PWD/src/services/device/workers/VideoEncoderTask.h \
    # 服务层 - 用户服务
    $$PWD/src/services/user/UserService.h \
    # 服务层 - 日志服务
    $$PWD/src/services/log/LogService.h \
    # 服务层 - 手柄服务
    $$PWD/src/services/input/JoystickService.h \
    # 基础设施层 - 串口
    $$PWD/src/infrastructure/serialport/SerialPortManager.h \
    $$PWD/src/infrastructure/serialport/MessageProtocol.h \
    # 基础设施层 - UDP
    $$PWD/src/infrastructure/udp/UdpManager.h \
    # 基础设施层 - 数据库
    $$PWD/src/infrastructure/database/UserRepository.h \
    $$PWD/src/infrastructure/database/LogRepository.h \
    $$PWD/src/infrastructure/database/DatabaseUtils.h \
    # 设备编解码器
    $$PWD/src/domain/devices/camera/codecs/CameraCodec.h \
    $$PWD/src/domain/devices/motor/codecs/MotorCodec.h \
    $$PWD/src/domain/devices/cylinder/codecs/CylinderCodec.h \
    # 命令、事件、查询
    $$PWD/src/commands/SerialCommands.h \
    $$PWD/src/commands/UdpCommands.h \
    $$PWD/src/commands/ConfigCommands.h \
    $$PWD/src/commands/ErrorCommands.h \
    $$PWD/src/commands/SecurityCommands.h \
    $$PWD/src/commands/DeviceCommands.h \
    $$PWD/src/events/SerialEvents.h \
    $$PWD/src/events/ConfigEvents.h \
    $$PWD/src/events/ErrorEvents.h \
    $$PWD/src/events/SecurityEvents.h \
    $$PWD/src/events/DeviceEvents.h \
    $$PWD/src/events/JoystickEvents.h \
    $$PWD/src/events/CameraEvents.h \
    $$PWD/src/events/UdpEvents.h \
    $$PWD/src/events/LogEvents.h \
    $$PWD/src/queries/SerialQueries.h \
    $$PWD/src/queries/DeviceQueries.h \
    # 处理器
    $$PWD/src/handlers/SerialCommandHandler.h \
    $$PWD/src/handlers/UdpCommandHandler.h \
    $$PWD/src/handlers/DeviceCommandHandler.h \
    # 视图模型层
    $$PWD/src/viewmodels/SerialTestViewModel.h \
    $$PWD/src/viewmodels/MotorTestViewModel.h \
    $$PWD/src/viewmodels/CylinderTestViewModel.h \
    $$PWD/src/viewmodels/CameraTestViewModel.h \
    $$PWD/src/viewmodels/DeviceConfigTestViewModel.h \
    $$PWD/src/viewmodels/LoginViewModel.h \
    $$PWD/src/viewmodels/UserManagementViewModel.h \
    $$PWD/src/viewmodels/LogViewModel.h \
    $$PWD/src/viewmodels/JoystickViewModel.h \
    $$PWD/src/viewmodels/UdpTestViewModel.h \
    $$PWD/src/viewmodels/SystemStateViewModel.h \
    $$PWD/src/viewmodels/ThreeDSceneAdapter.h \
    $$PWD/src/viewmodels/ThreeDViewModel.h \
    $$PWD/src/viewmodels/VideoImageProvider.h \
    $$PWD/src/viewmodels/OperationViewModel.h \
    $$PWD/src/viewmodels/AutoModeViewModel.h \
    $$PWD/src/infrastructure/input/JoystickHardware.h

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
    
    # FFmpeg库链接（用于视频解码/编码）
    LIBS += -lavformat -lavcodec -lavutil -lswscale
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
