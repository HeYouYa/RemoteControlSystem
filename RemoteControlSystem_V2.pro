# RemoteControlSystem_V2.pro
# 远程控制系统 V2 主项目文件

QT += core gui widgets qml quick quickcontrols2 network serialport sql concurrent 3dcore 3drender 3dinput 3dextras charts

CONFIG += c++17

TARGET = RemoteControlSystem_V2
TEMPLATE = app

QT_CHARTS_USE_NAMESPACE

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
    $$PWD/src/core/event/EventBus.cpp \
    $$PWD/src/core/CoreArchitecture.cpp \
    # 通用基类
    $$PWD/src/common/base/BaseService.cpp \
    $$PWD/src/viewmodels/base/BaseViewModel.cpp \
    $$PWD/src/viewmodels/base/BaseMultiDeviceViewModel.cpp \
    # 应用层
    $$PWD/src/application/bootstrap/ApplicationBootstrap.cpp \
    $$PWD/src/application/lifecycle/ServiceLifecycleManager.cpp \
    $$PWD/src/application/config/ConfigurationManager.cpp \
    $$PWD/src/application/log/LogFormatter.cpp \
    $$PWD/src/application/log/LogManager.cpp \
    $$PWD/src/application/log/ThreeDDataLogger.cpp \
    $$PWD/src/application/log/TrackingDataLogger.cpp \
    $$PWD/src/application/error/ErrorCode.cpp \
    $$PWD/src/application/error/ErrorManager.cpp \
    $$PWD/src/application/security/PermissionManager.cpp \
    # 服务层 - 通信服务
    $$PWD/src/services/communication/CommunicationService.cpp \
    $$PWD/src/services/communication/SerialConnectionInstance.cpp \
    $$PWD/src/services/communication/UdpConnectionInstance.cpp \
    # 服务层 - 设备服务
    $$PWD/src/services/device/MotorService.cpp \
    $$PWD/src/services/device/CylinderService.cpp \
    $$PWD/src/services/device/CameraService.cpp \
    $$PWD/src/services/device/camera/GimbalController.cpp \
    $$PWD/src/services/device/camera/VideoStreamController.cpp \
    $$PWD/src/services/device/camera/CameraResponseParser.cpp \
    $$PWD/src/services/device/camera/CameraCommandController.cpp \
    $$PWD/src/services/device/camera/CameraTrackingController.cpp \
    $$PWD/src/services/device/camera/CameraConnectionController.cpp \
    $$PWD/src/services/device/workers/VideoDecoderWorker.cpp \
    $$PWD/src/services/device/workers/VideoEncoderTask.cpp \
    # 服务层 - 用户服务
    $$PWD/src/services/user/UserService.cpp \
    # 服务层 - 手柄服务
    $$PWD/src/services/input/JoystickService.cpp \
    # 服务层 - AI跟踪服务
    $$PWD/src/services/ai/AITrackingService.cpp \
    $$PWD/src/services/ai/HardwareAITracker.cpp \
    $$PWD/src/services/ai/SoftwareAITracker.cpp \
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
    $$PWD/src/domain/devices/ai/codecs/AITrackingCodec.cpp \
    $$PWD/src/domain/devices/trajectory/codecs/TrajectoryCodec.cpp \
    # 视图模型层
    $$PWD/src/viewmodels/testing/SerialTestViewModel.cpp \
    $$PWD/src/viewmodels/testing/MotorTestViewModel.cpp \
    $$PWD/src/viewmodels/testing/CylinderTestViewModel.cpp \
    $$PWD/src/viewmodels/testing/CameraTestViewModel.cpp \
    $$PWD/src/viewmodels/testing/DeviceConfigTestViewModel.cpp \
    $$PWD/src/viewmodels/auth/LoginViewModel.cpp \
    $$PWD/src/viewmodels/root/RootViewModel.cpp \
    $$PWD/src/viewmodels/factory/ViewModelFactory.cpp \
    $$PWD/src/viewmodels/system/UserManagementViewModel.cpp \
    $$PWD/src/viewmodels/system/LogViewModel.cpp \
    $$PWD/src/viewmodels/system/SystemStateViewModel.cpp \
    $$PWD/src/viewmodels/system/OperationViewModel.cpp \
    $$PWD/src/viewmodels/visualization/ThreeDSceneAdapter.cpp \
    $$PWD/src/viewmodels/visualization/AssimpModelLoader.cpp \
    $$PWD/src/viewmodels/visualization/ThreeDViewModel.cpp \
    $$PWD/src/viewmodels/testing/VideoImageProvider.cpp \
    $$PWD/src/infrastructure/input/JoystickHardware.cpp \
    # 通信 ViewModel
    $$PWD/src/viewmodels/communication/SerialPortsViewModel.cpp \
    $$PWD/src/viewmodels/communication/UdpConnectionsViewModel.cpp \
    $$PWD/src/viewmodels/communication/CommunicationStatusViewModel.cpp \
    $$PWD/src/viewmodels/communication/ConnectionManagerViewModel.cpp \
    # 设备状态 ViewModel
    $$PWD/src/viewmodels/devices/DeviceStatusViewModel.cpp \
    $$PWD/src/viewmodels/devices/MotorsViewModel.cpp \
    $$PWD/src/viewmodels/devices/CylindersViewModel.cpp \
    $$PWD/src/viewmodels/devices/CamerasViewModel.cpp \
    $$PWD/src/viewmodels/devices/JoysticksViewModel.cpp \
    # 配置 ViewModel
    $$PWD/src/viewmodels/configuration/DeviceConfigViewModel.cpp \
    # 操作 ViewModel
    $$PWD/src/viewmodels/operation/ManualModeViewModel.cpp \
    $$PWD/src/viewmodels/operation/AutoModeViewModel.cpp

# 头文件
HEADERS += \
    # 核心架构
    $$PWD/src/core/container/ServiceContainer.h \
    $$PWD/src/core/event/EventBus.h \
    $$PWD/src/core/CoreArchitecture.h \
    # 应用层
    $$PWD/src/application/bootstrap/ApplicationBootstrap.h \
    $$PWD/src/application/lifecycle/ServiceLifecycleManager.h \
    $$PWD/src/application/config/ConfigurationManager.h \
    $$PWD/src/application/config/DefaultConfigs.h \
    $$PWD/src/application/log/LogLevel.h \
    $$PWD/src/application/log/LogFormatter.h \
    $$PWD/src/application/log/LogManager.h \
    $$PWD/src/application/log/ThreeDDataLogger.h \
    $$PWD/src/application/log/TrackingDataLogger.h \
    $$PWD/src/application/error/ErrorCode.h \
    $$PWD/src/application/error/ErrorManager.h \
    $$PWD/src/application/security/PermissionManager.h \
    # 通用类型和接口
    $$PWD/src/common/types/CoreTypes.h \
    # 基础类
    $$PWD/src/common/base/BaseEvent.h \
    $$PWD/src/common/base/BaseService.h \
    $$PWD/src/viewmodels/base/BaseViewModel.h \
    $$PWD/src/viewmodels/base/BaseMultiDeviceViewModel.h \
    # 接口定义
    $$PWD/src/common/interfaces/IEvent.h \
    # 服务层 - 通信服务
    $$PWD/src/services/communication/CommunicationService.h \
    $$PWD/src/services/communication/SerialConnectionInstance.h \
    $$PWD/src/services/communication/UdpConnectionInstance.h \
    # 服务层 - 设备服务
    $$PWD/src/services/device/MotorService.h \
    $$PWD/src/services/device/CylinderService.h \
    $$PWD/src/services/device/CameraService.h \
    $$PWD/src/services/device/camera/GimbalController.h \
    $$PWD/src/services/device/camera/VideoStreamController.h \
    $$PWD/src/services/device/camera/GimbalLimits.h \
    $$PWD/src/services/device/camera/CoordinateTransform.h \
    $$PWD/src/services/device/camera/CameraResponseParser.h \
    $$PWD/src/services/device/camera/CameraCommandController.h \
    $$PWD/src/services/device/camera/CameraTrackingController.h \
    $$PWD/src/services/device/camera/CameraConnectionController.h \
    $$PWD/src/services/device/workers/VideoDecoderWorker.h \
    $$PWD/src/services/device/workers/VideoEncoderTask.h \
    # 服务层 - 用户服务
    $$PWD/src/services/user/UserService.h \
    # 服务层 - 手柄服务
    $$PWD/src/services/input/JoystickService.h \
    # 服务层 - AI跟踪服务
    $$PWD/src/services/ai/AITrackingService.h \
    $$PWD/src/services/ai/HardwareAITracker.h \
    $$PWD/src/services/ai/SoftwareAITracker.h \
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
    $$PWD/src/domain/devices/ai/codecs/AITrackingCodec.h \
    $$PWD/src/domain/devices/trajectory/codecs/TrajectoryCodec.h \
    $$PWD/src/common/types/AITrackingTypes.h \
    # 事件
    $$PWD/src/events/ConfigEvents.h \
    $$PWD/src/events/UserEvents.h \
    $$PWD/src/events/LogEvents.h \
    # 视图模型层
    $$PWD/src/viewmodels/testing/SerialTestViewModel.h \
    $$PWD/src/viewmodels/testing/MotorTestViewModel.h \
    $$PWD/src/viewmodels/testing/CylinderTestViewModel.h \
    $$PWD/src/viewmodels/testing/CameraTestViewModel.h \
    $$PWD/src/viewmodels/testing/DeviceConfigTestViewModel.h \
    $$PWD/src/viewmodels/auth/LoginViewModel.h \
    $$PWD/src/viewmodels/root/RootViewModel.h \
    $$PWD/src/viewmodels/factory/ViewModelFactory.h \
    $$PWD/src/viewmodels/system/UserManagementViewModel.h \
    $$PWD/src/viewmodels/system/LogViewModel.h \
    $$PWD/src/viewmodels/system/SystemStateViewModel.h \
    $$PWD/src/viewmodels/system/OperationViewModel.h \
    $$PWD/src/viewmodels/visualization/ThreeDSceneAdapter.h \
    $$PWD/src/viewmodels/visualization/AssimpModelLoader.h \
    $$PWD/src/viewmodels/visualization/ThreeDViewModel.h \
    $$PWD/src/viewmodels/testing/VideoImageProvider.h \
    $$PWD/src/infrastructure/input/JoystickHardware.h \
    # 通信 ViewModel
    $$PWD/src/viewmodels/communication/SerialPortsViewModel.h \
    $$PWD/src/viewmodels/communication/UdpConnectionsViewModel.h \
    $$PWD/src/viewmodels/communication/CommunicationStatusViewModel.h \
    $$PWD/src/viewmodels/communication/ConnectionManagerViewModel.h \
    # 设备状态 ViewModel
    $$PWD/src/viewmodels/devices/DeviceStatusViewModel.h \
    $$PWD/src/viewmodels/devices/MotorsViewModel.h \
    $$PWD/src/viewmodels/devices/CylindersViewModel.h \
    $$PWD/src/viewmodels/devices/CamerasViewModel.h \
    $$PWD/src/viewmodels/devices/JoysticksViewModel.h \
    # 配置 ViewModel
    $$PWD/src/viewmodels/configuration/DeviceConfigViewModel.h \
    # 操作 ViewModel
    $$PWD/src/viewmodels/operation/ManualModeViewModel.h \
    $$PWD/src/viewmodels/operation/AutoModeViewModel.h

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
    
    # Assimp库链接（用于3D模型加载，替代SceneLoader以获得完全的Transform控制）
    LIBS += -lassimp
    message("Assimp library linked for 3D model loading")
    
    # ============================================================================
    # OpenCV配置 (用于软件区域跟踪)
    # ============================================================================
    # 使用pkg-config查找OpenCV
    CONFIG += link_pkgconfig
    packagesExist(opencv4) {
        PKGCONFIG += opencv4
        DEFINES += OPENCV_AVAILABLE=1
        message("OpenCV 4.x found via pkg-config")
    } else {
        # 尝试手动配置OpenCV
        exists(/usr/include/opencv4/opencv2/core.hpp) {
            INCLUDEPATH += /usr/include/opencv4
            LIBS += -lopencv_core -lopencv_imgproc -lopencv_video -lopencv_tracking
            DEFINES += OPENCV_AVAILABLE=1
            message("OpenCV found at /usr/include/opencv4")
        } else:exists(/usr/local/include/opencv4/opencv2/core.hpp) {
            INCLUDEPATH += /usr/local/include/opencv4
            LIBS += -L/usr/local/lib -lopencv_core -lopencv_imgproc -lopencv_video -lopencv_tracking
            DEFINES += OPENCV_AVAILABLE=1
            message("OpenCV found at /usr/local/include/opencv4")
        } else {
            warning("OpenCV 4.x not found. Software region tracking will be disabled.")
            warning("To enable software tracking, please install OpenCV:")
            warning("  Ubuntu/Debian: sudo apt install libopencv-dev")
            warning("  Fedora: sudo dnf install opencv-devel")
        }
    }
}

macx {
    # macOS配置
    ICON = $$PWD/resources/icons/app.icns
    
    # ============================================================================
    # OpenCV配置 (用于软件区域跟踪)
    # Requirements: 0.1, 0.2, 0.3
    # ============================================================================
    # 使用pkg-config查找OpenCV (Homebrew安装)
    CONFIG += link_pkgconfig
    packagesExist(opencv4) {
        PKGCONFIG += opencv4
        DEFINES += OPENCV_AVAILABLE=1
        message("OpenCV 4.x found via pkg-config")
    } else {
        # 尝试Homebrew默认路径
        exists(/usr/local/opt/opencv/include/opencv4/opencv2/core.hpp) {
            INCLUDEPATH += /usr/local/opt/opencv/include/opencv4
            LIBS += -L/usr/local/opt/opencv/lib -lopencv_core -lopencv_imgproc -lopencv_video -lopencv_tracking
            DEFINES += OPENCV_AVAILABLE=1
            message("OpenCV found at /usr/local/opt/opencv")
        } else:exists(/opt/homebrew/opt/opencv/include/opencv4/opencv2/core.hpp) {
            # Apple Silicon Homebrew路径
            INCLUDEPATH += /opt/homebrew/opt/opencv/include/opencv4
            LIBS += -L/opt/homebrew/opt/opencv/lib -lopencv_core -lopencv_imgproc -lopencv_video -lopencv_tracking
            DEFINES += OPENCV_AVAILABLE=1
            message("OpenCV found at /opt/homebrew/opt/opencv")
        } else {
            warning("OpenCV 4.x not found. Software region tracking will be disabled.")
            warning("To enable software tracking, please install OpenCV:")
            warning("  macOS: brew install opencv")
        }
    }
}

# 输出信息
message("项目名称: $$TARGET")
message("Qt版本: $$QT_VERSION")
message("编译器: $$QMAKE_CXX")
message("目标目录: $$DESTDIR")
