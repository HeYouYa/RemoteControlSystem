import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../../styles"

/**
 * @brief 设置表格组件
 * 
 * 实现固定表头+可滚动数据区的表格
 * 支持可编辑单元格和列宽按比例分配
 * 
 * Requirements: 5.2, 7.1, 7.2, 7.3, 7.4
 */
Rectangle {
    id: root
    
    // ==================== 属性 ====================
    
    /** 列定义数组，每项包含: { title, field, width (比例), type, options } */
    property var columns: []
    
    /** 数据模型 */
    property var model: []
    
    /** 当前选中行索引 */
    property int selectedIndex: -1
    
    /** 是否可编辑 */
    property bool editable: true
    
    /** 行高 */
    property int rowHeight: SettingsStyle.tableRowHeight
    
    /** 表头高度 */
    property int headerHeight: SettingsStyle.tableHeaderHeight
    
    // ==================== 信号 ====================
    
    /** 单元格值变更信号 */
    signal cellValueChanged(int rowIndex, string field, var newValue)
    
    /** 行选中信号 */
    signal rowSelected(int rowIndex)
    
    /** 行双击信号 */
    signal rowDoubleClicked(int rowIndex)
    
    // ==================== 样式属性 (使用 SettingsStyle 统一规范) ====================
    
    /** 表头背景色 */
    property color headerBackground: SettingsStyle.tableHeaderBackground
    
    /** 表头文字颜色 */
    property color headerTextColor: SettingsStyle.textSecondary
    
    /** 行背景色 */
    property color rowBackground: SettingsStyle.tableRowBackground
    
    /** 交替行背景色 */
    property color alternateRowBackground: SettingsStyle.tableAlternateRowBackground
    
    /** 选中行背景色 */
    property color selectedRowBackground: SettingsStyle.tableSelectedRowBackground
    
    /** 悬停行背景色 */
    property color hoverRowBackground: SettingsStyle.tableHoverRowBackground
    
    /** 边框颜色 */
    property color borderColor: SettingsStyle.cardBorder
    
    /** 单元格文字颜色 */
    property color cellTextColor: SettingsStyle.textInput
    
    // ==================== 布局属性 ====================
    
    Layout.fillWidth: true
    Layout.fillHeight: true
    
    color: rowBackground
    border.color: borderColor
    border.width: 1
    radius: 0
    clip: true
    
    // ==================== 内部布局 ====================
    
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        
        // 表头
        Rectangle {
            id: headerRow
            Layout.fillWidth: true
            Layout.preferredHeight: headerHeight
            color: headerBackground
            
            // 底部边框
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: borderColor
            }
            
            Row {
                anchors.fill: parent
                
                Repeater {
                    model: columns
                    
                    Rectangle {
                        width: calculateColumnWidth(modelData.width)
                        height: headerHeight
                        color: "transparent"
                        
                        // 右边框
                        Rectangle {
                            anchors.right: parent.right
                            width: 1
                            height: parent.height
                            color: borderColor
                            visible: index < columns.length - 1
                        }
                        
                        Text {
                            anchors.fill: parent
                            anchors.leftMargin: SettingsStyle.elementSpacing
                            anchors.rightMargin: SettingsStyle.elementSpacing
                            text: modelData.title || ""
                            font.pixelSize: SettingsStyle.tableHeaderSize
                            font.bold: SettingsStyle.tableHeaderBold
                            color: headerTextColor
                            verticalAlignment: Text.AlignVCenter
                            horizontalAlignment: Text.AlignLeft
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
        
        // 数据区域（可滚动）
        ListView {
            id: dataListView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: root.model
            boundsBehavior: Flickable.StopAtBounds
            
            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }
            
            delegate: Rectangle {
                id: rowDelegate
                width: dataListView.width
                height: rowHeight
                color: {
                    if (index === selectedIndex) return selectedRowBackground
                    if (rowMouseArea.containsMouse) return hoverRowBackground
                    return index % 2 === 0 ? rowBackground : alternateRowBackground
                }
                
                // 底部边框
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 1
                    color: borderColor
                }
                
                MouseArea {
                    id: rowMouseArea
                    anchors.fill: parent
                    hoverEnabled: true
                    
                    onClicked: {
                        selectedIndex = index
                        rowSelected(index)
                    }
                    
                    onDoubleClicked: {
                        rowDoubleClicked(index)
                    }
                }
                
                Row {
                    anchors.fill: parent
                    
                    Repeater {
                        model: columns
                        
                        Rectangle {
                            width: calculateColumnWidth(modelData.width)
                            height: rowHeight
                            color: "transparent"
                            
                            // 右边框
                            Rectangle {
                                anchors.right: parent.right
                                width: 1
                                height: parent.height
                                color: borderColor
                                visible: index < columns.length - 1
                            }
                            
                            // 单元格内容加载器
                            Loader {
                                anchors.fill: parent
                                anchors.margins: 4
                                
                                sourceComponent: getCellComponent(modelData.type || "text")
                                
                                onLoaded: {
                                    if (item) {
                                        var rowData = root.model[rowDelegate.ListView.view.currentIndex !== undefined ? 
                                                                  rowDelegate.ListView.view.indexAt(rowDelegate.x, rowDelegate.y) : 0]
                                        // 使用正确的行索引
                                        var actualRowIndex = rowDelegate.ListView.view ? 
                                                            root.model.indexOf(root.model[index]) : index
                                        
                                        item.cellValue = getCellValue(rowDelegate, modelData.field)
                                        item.cellField = modelData.field
                                        item.cellRowIndex = rowDelegate.ListView.view ? 
                                                           dataListView.indexAt(rowDelegate.x, rowDelegate.y + rowHeight/2) : 0
                                        item.cellOptions = modelData.options || []
                                        item.cellEditable = editable && (modelData.editable !== false)
                                    }
                                }
                            }
                        }
                    }
                }
                
                // 获取单元格值的辅助函数
                function getCellValue(row, field) {
                    var rowData = root.model[index]
                    if (rowData && field) {
                        return rowData[field] !== undefined ? rowData[field] : ""
                    }
                    return ""
                }
            }
        }
    }
    
    // ==================== 单元格组件 ====================
    
    // 文本单元格
    Component {
        id: textCellComponent
        
        Item {
            property var cellValue: ""
            property string cellField: ""
            property int cellRowIndex: 0
            property var cellOptions: []
            property bool cellEditable: true
            
            TextField {
                id: cellTextField
                anchors.fill: parent
                text: cellValue
                font.pixelSize: SettingsStyle.inputSize
                color: cellTextColor
                readOnly: !cellEditable
                visible: cellEditable
                
                background: Rectangle {
                    color: cellTextField.activeFocus ? SettingsStyle.inputBackground : "transparent"
                    border.color: cellTextField.activeFocus ? SettingsStyle.inputFocusBorder : "transparent"
                    border.width: 1
                    radius: SettingsStyle.inputRadius
                }
                
                onTextChanged: {
                    if (activeFocus && text !== cellValue) {
                        root.cellValueChanged(cellRowIndex, cellField, text)
                    }
                }
            }
            
            Text {
                anchors.fill: parent
                anchors.leftMargin: 4
                text: cellValue
                font.pixelSize: SettingsStyle.inputSize
                color: cellTextColor
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                visible: !cellEditable
            }
        }
    }
    
    // 下拉框单元格
    Component {
        id: comboCellComponent
        
        Item {
            property var cellValue: ""
            property string cellField: ""
            property int cellRowIndex: 0
            property var cellOptions: []
            property bool cellEditable: true
            
            ComboBox {
                anchors.fill: parent
                model: cellOptions
                currentIndex: {
                    if (typeof cellValue === "number") return cellValue
                    var idx = cellOptions.indexOf(cellValue)
                    return idx >= 0 ? idx : 0
                }
                enabled: cellEditable
                font.pixelSize: SettingsStyle.inputSize
                
                onCurrentIndexChanged: {
                    if (activeFocus) {
                        root.cellValueChanged(cellRowIndex, cellField, currentIndex)
                    }
                }
            }
        }
    }
    
    // 复选框单元格
    Component {
        id: checkboxCellComponent
        
        Item {
            property var cellValue: false
            property string cellField: ""
            property int cellRowIndex: 0
            property var cellOptions: []
            property bool cellEditable: true
            
            CheckBox {
                anchors.centerIn: parent
                checked: cellValue === true
                enabled: cellEditable
                
                onCheckedChanged: {
                    root.cellValueChanged(cellRowIndex, cellField, checked)
                }
            }
        }
    }
    
    // 数字单元格
    Component {
        id: numberCellComponent
        
        Item {
            property var cellValue: 0
            property string cellField: ""
            property int cellRowIndex: 0
            property var cellOptions: []
            property bool cellEditable: true
            
            SpinBox {
                anchors.fill: parent
                value: typeof cellValue === "number" ? cellValue : parseInt(cellValue) || 0
                from: cellOptions.length > 0 ? (cellOptions[0] || 0) : -999999
                to: cellOptions.length > 1 ? (cellOptions[1] || 999999) : 999999
                editable: cellEditable
                font.pixelSize: SettingsStyle.inputSize
                
                onValueChanged: {
                    if (activeFocus) {
                        root.cellValueChanged(cellRowIndex, cellField, value)
                    }
                }
            }
        }
    }
    
    // ==================== 辅助函数 ====================
    
    /** 计算列宽（基于比例） */
    function calculateColumnWidth(widthRatio) {
        if (!widthRatio) return 100
        var totalWidth = root.width - 2 // 减去边框
        var scrollBarWidth = dataListView.ScrollBar.vertical.visible ? 12 : 0
        return (totalWidth - scrollBarWidth) * widthRatio
    }
    
    /** 获取单元格组件 */
    function getCellComponent(type) {
        switch (type) {
            case "combo":
                return comboCellComponent
            case "checkbox":
                return checkboxCellComponent
            case "number":
                return numberCellComponent
            case "text":
            default:
                return textCellComponent
        }
    }
    
    /** 刷新表格 */
    function refresh() {
        dataListView.model = []
        dataListView.model = root.model
    }
    
    /** 滚动到指定行 */
    function scrollToRow(rowIndex) {
        dataListView.positionViewAtIndex(rowIndex, ListView.Center)
    }
    
    /** 获取选中行数据 */
    function getSelectedRowData() {
        if (selectedIndex >= 0 && selectedIndex < model.length) {
            return model[selectedIndex]
        }
        return null
    }
}
