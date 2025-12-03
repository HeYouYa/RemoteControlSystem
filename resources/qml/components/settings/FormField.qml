import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../../styles"

/**
 * @brief 表单字段组件
 * 
 * 实现标签+输入控件的水平布局
 * 支持不同类型输入（TextField、ComboBox、SpinBox、Switch）
 * 
 * Requirements: 5.3, 7.1, 7.2, 7.3, 7.4
 */
Item {
    id: root
    
    // ==================== 属性 ====================
    
    /** 字段标签 */
    property string label: ""
    
    /** 字段类型: "text", "combo", "spinbox", "switch", "custom" */
    property string fieldType: "text"
    
    /** 当前值 */
    property var value: ""
    
    /** ComboBox 选项列表 */
    property var options: []
    
    /** SpinBox 最小值 */
    property int minValue: 0
    
    /** SpinBox 最大值 */
    property int maxValue: 100
    
    /** SpinBox 步进值 */
    property int stepSize: 1
    
    /** TextField 占位符文本 */
    property string placeholder: ""
    
    /** 是否只读 */
    property bool readOnly: false
    
    /** 标签宽度（0表示自动） */
    property int labelWidth: 0
    
    /** 输入控件宽度（0表示填满） */
    property int inputWidth: 0
    
    /** 自定义输入控件 */
    property alias customInput: customInputContainer.data
    
    /** 后缀文本（如单位） */
    property string suffix: ""
    
    // ==================== 信号 ====================
    
    /** 值变更信号 */
    signal valueChanged(var newValue)
    
    // ==================== 样式属性 (使用 SettingsStyle 统一规范) ====================
    
    /** 标签颜色 */
    property color labelColor: SettingsStyle.textSecondary
    
    /** 输入框背景色 */
    property color inputBackground: SettingsStyle.inputBackground
    
    /** 输入框边框色 */
    property color inputBorder: SettingsStyle.inputBorder
    
    /** 输入框聚焦边框色 */
    property color inputFocusBorder: SettingsStyle.inputFocusBorder
    
    /** 输入框文字颜色 */
    property color inputTextColor: SettingsStyle.textInput
    
    // ==================== 布局属性 ====================
    
    Layout.fillWidth: true
    implicitHeight: SettingsStyle.inputHeight
    height: SettingsStyle.inputHeight
    
    // ==================== 内部布局 ====================
    
    RowLayout {
        anchors.fill: parent
        spacing: SettingsStyle.elementSpacing
        
        // 标签
        Text {
            id: labelText
            visible: label !== ""
            text: label
            font.pixelSize: SettingsStyle.labelSize
            color: labelColor
            verticalAlignment: Text.AlignVCenter
            Layout.preferredWidth: labelWidth > 0 ? labelWidth : implicitWidth
            Layout.alignment: Qt.AlignVCenter
        }
        
        // TextField 输入
        TextField {
            id: textField
            visible: fieldType === "text"
            text: value
            placeholderText: placeholder
            readOnly: root.readOnly
            font.pixelSize: SettingsStyle.inputSize
            Layout.fillWidth: inputWidth === 0
            Layout.preferredWidth: inputWidth > 0 ? inputWidth : -1
            Layout.preferredHeight: SettingsStyle.inputHeight
            
            background: Rectangle {
                color: inputBackground
                border.color: textField.activeFocus ? inputFocusBorder : inputBorder
                border.width: 1
                radius: SettingsStyle.inputRadius
            }
            
            onTextChanged: {
                if (visible && text !== value) {
                    root.valueChanged(text)
                }
            }
        }
        
        // ComboBox 输入
        ComboBox {
            id: comboBox
            visible: fieldType === "combo"
            model: options
            currentIndex: {
                if (typeof value === "number") return value
                return options.indexOf(value)
            }
            enabled: !root.readOnly
            font.pixelSize: SettingsStyle.inputSize
            Layout.fillWidth: inputWidth === 0
            Layout.preferredWidth: inputWidth > 0 ? inputWidth : -1
            Layout.preferredHeight: SettingsStyle.inputHeight
            
            background: Rectangle {
                color: inputBackground
                border.color: comboBox.activeFocus ? inputFocusBorder : inputBorder
                border.width: 1
                radius: SettingsStyle.inputRadius
            }
            
            onCurrentIndexChanged: {
                if (visible) {
                    root.valueChanged(currentIndex)
                }
            }
        }
        
        // SpinBox 输入
        SpinBox {
            id: spinBox
            visible: fieldType === "spinbox"
            value: typeof root.value === "number" ? root.value : 0
            from: minValue
            to: maxValue
            stepSize: root.stepSize
            editable: !root.readOnly
            font.pixelSize: SettingsStyle.inputSize
            Layout.fillWidth: inputWidth === 0
            Layout.preferredWidth: inputWidth > 0 ? inputWidth : -1
            Layout.preferredHeight: SettingsStyle.inputHeight
            
            background: Rectangle {
                color: inputBackground
                border.color: spinBox.activeFocus ? inputFocusBorder : inputBorder
                border.width: 1
                radius: SettingsStyle.inputRadius
            }
            
            onValueChanged: {
                if (visible) {
                    root.valueChanged(value)
                }
            }
        }
        
        // Switch 输入
        Switch {
            id: switchControl
            visible: fieldType === "switch"
            checked: value === true
            enabled: !root.readOnly
            Layout.preferredHeight: SettingsStyle.inputHeight
            Layout.alignment: Qt.AlignVCenter
            
            onCheckedChanged: {
                if (visible) {
                    root.valueChanged(checked)
                }
            }
        }
        
        // 自定义输入容器
        Item {
            id: customInputContainer
            visible: fieldType === "custom"
            Layout.fillWidth: inputWidth === 0
            Layout.preferredWidth: inputWidth > 0 ? inputWidth : -1
            Layout.preferredHeight: SettingsStyle.inputHeight
        }
        
        // 后缀文本
        Text {
            visible: suffix !== ""
            text: suffix
            font.pixelSize: SettingsStyle.helperSize
            color: labelColor
            verticalAlignment: Text.AlignVCenter
            Layout.alignment: Qt.AlignVCenter
        }
    }
    
    // ==================== 公共方法 ====================
    
    /** 获取当前值 */
    function getValue() {
        switch (fieldType) {
            case "text":
                return textField.text
            case "combo":
                return comboBox.currentIndex
            case "spinbox":
                return spinBox.value
            case "switch":
                return switchControl.checked
            default:
                return value
        }
    }
    
    /** 设置当前值 */
    function setValue(newValue) {
        value = newValue
    }
}
