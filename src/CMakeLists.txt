# 源代码CMakeLists.txt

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
