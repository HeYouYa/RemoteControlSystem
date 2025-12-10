# 源代码CMakeLists.txt

# ============================================================================
# OpenCV配置 (用于软件区域跟踪)
# Requirements: 0.1, 0.2, 0.3
# ============================================================================
find_package(OpenCV 4.0 COMPONENTS core imgproc video tracking)

if(NOT OpenCV_FOUND)
    message(WARNING "OpenCV 4.x not found. Software region tracking will be disabled.\n"
                    "To enable software tracking, please install OpenCV:\n"
                    "  Ubuntu/Debian: sudo apt install libopencv-dev\n"
                    "  Fedora: sudo dnf install opencv-devel\n"
                    "  macOS: brew install opencv\n"
                    "  Windows: Download from https://opencv.org/releases/")
    set(OPENCV_AVAILABLE OFF)
else()
    message(STATUS "OpenCV ${OpenCV_VERSION} found")
    message(STATUS "OpenCV include dirs: ${OpenCV_INCLUDE_DIRS}")
    message(STATUS "OpenCV libraries: ${OpenCV_LIBS}")
    set(OPENCV_AVAILABLE ON)
endif()

# 收集所有源文件
file(GLOB_RECURSE CORE_SOURCES
    "core/*.cpp"
    "core/*.h"
)

file(GLOB_RECURSE SERVICE_SOURCES
    "services/*.cpp"
    "services/*.h"
)

file(GLOB_RECURSE APPLICATION_SOURCES
    "application/*.cpp"
    "application/*.h"
)

file(GLOB_RECURSE VIEWMODEL_SOURCES
    "viewmodels/*.cpp"
    "viewmodels/*.h"
)

file(GLOB_RECURSE INFRASTRUCTURE_SOURCES
    "infrastructure/*.cpp"
    "infrastructure/*.h"
)

file(GLOB_RECURSE COMMON_SOURCES
    "common/*.cpp"
    "common/*.h"
)

# 主程序源文件
set(MAIN_SOURCES
    main.cpp
)

# 所有源文件
set(ALL_SOURCES
    ${MAIN_SOURCES}
    ${CORE_SOURCES}
    ${SERVICE_SOURCES}
    ${APPLICATION_SOURCES}
    ${VIEWMODEL_SOURCES}
    ${INFRASTRUCTURE_SOURCES}
    ${COMMON_SOURCES}
)

# 创建可执行文件
add_executable(${PROJECT_NAME} ${ALL_SOURCES})

# 链接Qt5库
target_link_libraries(${PROJECT_NAME}
    Qt5::Core
    Qt5::Quick
    Qt5::QuickControls2
    Qt5::Widgets
    Qt5::Network
    Qt5::SerialPort
    Qt5::Sql
    Qt5::3DCore
    Qt5::3DRender
    Qt5::3DLogic
    Qt5::3DInput
    Qt5::3DExtras
    Qt5::Multimedia
    Qt5::MultimediaWidgets
)

# 链接OpenCV库 (如果可用)
if(OPENCV_AVAILABLE)
    target_link_libraries(${PROJECT_NAME}
        ${OpenCV_LIBS}
    )
    target_include_directories(${PROJECT_NAME} PRIVATE
        ${OpenCV_INCLUDE_DIRS}
    )
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        OPENCV_AVAILABLE=1
    )
    message(STATUS "OpenCV support enabled for ${PROJECT_NAME}")
endif()

# 设置目标属性
set_target_properties(${PROJECT_NAME} PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

# 包含目录
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_SOURCE_DIR}/services
    ${CMAKE_CURRENT_SOURCE_DIR}/application
    ${CMAKE_CURRENT_SOURCE_DIR}/viewmodels
    ${CMAKE_CURRENT_SOURCE_DIR}/infrastructure
)

# 编译定义
target_compile_definitions(${PROJECT_NAME} PRIVATE
    QT_QML_DEBUG
    QT_DEPRECATED_WARNINGS
)

# 安装规则
install(TARGETS ${PROJECT_NAME}
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
)
