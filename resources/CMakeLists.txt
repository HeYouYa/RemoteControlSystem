# 资源文件CMakeLists.txt

# QML资源文件
set(QML_SOURCES
    qml/views/LoginView.qml
    qml/views/OperationView.qml
    qml/views/SettingsView.qml
    qml/views/ThreeDView.qml
    qml/components/DeviceStatusIndicator.qml
    qml/components/ControlButton.qml
    qml/components/ParameterPanel.qml
    qml/styles/AppStyle.qml
)

# 创建QML资源文件
qt5_add_resources(QML_RESOURCES qml.qrc)

# 将资源添加到父目标
set(QML_RESOURCES ${QML_RESOURCES} PARENT_SCOPE)
