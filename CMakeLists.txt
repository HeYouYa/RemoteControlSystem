cmake_minimum_required(VERSION 3.16)

# 项目信息
project(RemoteControlSystem_V2 
    VERSION 2.0.0
    DESCRIPTION "四分裂间隔棒安装机器人远程遥控系统 V2"
    LANGUAGES CXX
)

# C++标准设置 (Qt 5.12.12兼容C++17)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 构建类型设置
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# 编译选项
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -Wall -Wextra")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")

# Qt设置
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# 查找Qt5组件
find_package(Qt5 5.12 REQUIRED COMPONENTS
    Core
    Quick
    QuickControls2
    Widgets
    Network
    SerialPort
    Sql
    3DCore
    3DRender
    3DLogic
    3DInput
    3DExtras
    Multimedia
    MultimediaWidgets
)

# 包含目录
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

# 添加子目录
add_subdirectory(src)
add_subdirectory(resources)

# 测试支持
option(BUILD_TESTS "Build tests" ON)
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# 安装设置
set(CMAKE_INSTALL_PREFIX ${CMAKE_BINARY_DIR}/install)

# 输出目录设置
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# 项目信息输出
message(STATUS "Project: ${PROJECT_NAME}")
message(STATUS "Version: ${PROJECT_VERSION}")
message(STATUS "Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "Qt Version: ${Qt5_VERSION}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
