import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

/**
 * @brief 通用通知/错误提示Dialog组件
 * 
 * 功能特性：
 * - 支持多种消息类型（Info, Warning, Error, Critical, Fatal, Success）
 * - 自动根据类型显示不同颜色和图标
 * - 支持显示错误代码、级别、消息和上下文
 * - 可配置按钮（确定、取消、是/否等）
 * - 支持自动关闭（可选）
 * 
 * 使用示例：
 * ```qml
 * NotificationDialog {
 *     id: notifyDialog
 * }
 * 
 * // 显示错误
 * notifyDialog.showError("4101", "Critical", "相机未连接", "请先连接相机设备")
 * 
 * // 显示成功消息
 * notifyDialog.showSuccess("操作成功", "设备已成功连接")
 * 
 * // 显示警告
 * notifyDialog.showWarning("注意", "设备温度过高")
 * ```
 */
Dialog {
    id: root
    
    // ==================== 公共属性 ====================
    
    /// 消息类型枚举
    enum MessageType {
        Info,       // 信息
        Warning,    // 警告
        Error,      // 错误
        Critical,   // 严重错误
        Fatal,      // 致命错误
        Success     // 成功
    }
    
    /// 当前消息类型
    property int messageType: NotificationDialog.MessageType.Info
    
    /// 错误代码（可选）
    property string errorCode: ""
    
    /// 错误级别（可选）
    property string errorLevel: ""
    
    /// 主要消息内容
    property string message: ""
    
    /// 上下文信息（可选）
    property string context: ""
    
    /// 是否自动关闭
    property bool autoClose: false
    
    /// 自动关闭延迟（毫秒）
    property int autoCloseDelay: 3000
    
    /// 是否显示详细信息
    property bool showDetails: true
    
    // ==================== Dialog配置 ====================
    
    modal: true
    anchors.centerIn: Overlay.overlay
    width: 600
    height: 250  // 固定高度避免绑定循环
    
    // 根据消息类型设置标题
    title: {
        switch(messageType) {
            case NotificationDialog.MessageType.Info: return "信息"
            case NotificationDialog.MessageType.Warning: return "警告"
            case NotificationDialog.MessageType.Error: return "错误"
            case NotificationDialog.MessageType.Critical: return "严重错误"
            case NotificationDialog.MessageType.Fatal: return "致命错误"
            case NotificationDialog.MessageType.Success: return "成功"
            default: return "通知"
        }
    }
    
    // ==================== 内容区域 ====================
    
    contentItem: ColumnLayout {
        spacing: 20
        
        // 图标和主要信息
        RowLayout {
            Layout.fillWidth: true
            spacing: 20
            
            // 消息类型图标
            Rectangle {
                Layout.preferredWidth: 60
                Layout.preferredHeight: 60
                radius: 30
                color: getTypeColor()
                
                Text {
                    text: getTypeIcon()
                    font.pixelSize: 36
                    font.bold: true
                    color: "white"
                    anchors.centerIn: parent
                }
            }
            
            // 消息内容
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10
                
                // 错误代码和级别（如果有）
                Text {
                    Layout.fillWidth: true
                    text: {
                        if (errorCode !== "" && errorLevel !== "") {
                            return "错误代码: " + errorCode + " [" + errorLevel + "]"
                        } else if (errorCode !== "") {
                            return "错误代码: " + errorCode
                        } else {
                            return ""
                        }
                    }
                    font.pixelSize: 12
                    color: "#666"
                    visible: text !== ""
                }
                
                // 主要消息
                Text {
                    Layout.fillWidth: true
                    text: message
                    font.pixelSize: 16
                    wrapMode: Text.WordWrap
                    color: "#333"
                }
                
                // 上下文信息（如果有）
                Text {
                    Layout.fillWidth: true
                    text: context
                    font.pixelSize: 12
                    color: "#999"
                    wrapMode: Text.WordWrap
                    visible: context !== "" && showDetails
                }
            }
        }
        
        // 分隔线
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: "#E0E0E0"
            visible: showDetails && (errorCode !== "" || context !== "")
        }
    }
    
    // ==================== 按钮配置 ====================
    
    standardButtons: Dialog.Ok
    
    // ==================== 信号处理 ====================
    
    onAccepted: {
        console.log("[NotificationDialog] 用户确认:", message)
    }
    
    onOpened: {
        console.log("[NotificationDialog] 显示通知:", messageType, message)
        
        // 如果启用自动关闭
        if (autoClose) {
            autoCloseTimer.restart()
        }
    }
    
    onClosed: {
        autoCloseTimer.stop()
    }
    
    // ==================== 自动关闭定时器 ====================
    
    Timer {
        id: autoCloseTimer
        interval: root.autoCloseDelay
        repeat: false
        onTriggered: {
            console.log("[NotificationDialog] 自动关闭")
            root.close()
        }
    }
    
    // ==================== 公共方法 ====================
    
    /**
     * @brief 显示错误消息
     * @param code 错误代码
     * @param level 错误级别
     * @param msg 错误消息
     * @param ctx 上下文信息（可选）
     */
    function showError(code, level, msg, ctx) {
        messageType = NotificationDialog.MessageType.Error
        errorCode = code || ""
        errorLevel = level || ""
        message = msg || "发生错误"
        context = ctx || ""
        autoClose = false
        open()
    }
    
    /**
     * @brief 显示严重错误消息
     * @param code 错误代码
     * @param level 错误级别
     * @param msg 错误消息
     * @param ctx 上下文信息（可选）
     */
    function showCriticalError(code, level, msg, ctx) {
        messageType = NotificationDialog.MessageType.Critical
        errorCode = code || ""
        errorLevel = level || ""
        message = msg || "发生严重错误"
        context = ctx || ""
        autoClose = false
        open()
    }
    
    /**
     * @brief 显示警告消息
     * @param title 警告标题
     * @param msg 警告消息
     * @param ctx 上下文信息（可选）
     */
    function showWarning(title, msg, ctx) {
        messageType = NotificationDialog.MessageType.Warning
        errorCode = ""
        errorLevel = ""
        message = msg || title || "警告"
        context = ctx || ""
        autoClose = false
        open()
    }
    
    /**
     * @brief 显示信息消息
     * @param title 信息标题
     * @param msg 信息消息
     * @param autoCloseEnabled 是否自动关闭
     */
    function showInfo(title, msg, autoCloseEnabled) {
        messageType = NotificationDialog.MessageType.Info
        errorCode = ""
        errorLevel = ""
        message = msg || title || "信息"
        context = ""
        autoClose = autoCloseEnabled || false
        open()
    }
    
    /**
     * @brief 显示成功消息
     * @param title 成功标题
     * @param msg 成功消息
     * @param autoCloseEnabled 是否自动关闭
     */
    function showSuccess(title, msg, autoCloseEnabled) {
        messageType = NotificationDialog.MessageType.Success
        errorCode = ""
        errorLevel = ""
        message = msg || title || "操作成功"
        context = ""
        autoClose = autoCloseEnabled !== undefined ? autoCloseEnabled : true
        open()
    }
    
    /**
     * @brief 显示致命错误消息
     * @param code 错误代码
     * @param level 错误级别
     * @param msg 错误消息
     * @param ctx 上下文信息（可选）
     */
    function showFatalError(code, level, msg, ctx) {
        messageType = NotificationDialog.MessageType.Fatal
        errorCode = code || ""
        errorLevel = level || ""
        message = msg || "发生致命错误"
        context = ctx || ""
        autoClose = false
        open()
    }
    
    // ==================== 私有方法 ====================
    
    /**
     * @brief 根据消息类型获取颜色
     */
    function getTypeColor() {
        switch(messageType) {
            case NotificationDialog.MessageType.Info:
                return "#2196F3"  // 蓝色
            case NotificationDialog.MessageType.Warning:
                return "#FFA500"  // 橙色
            case NotificationDialog.MessageType.Error:
                return "#FF5722"  // 深橙色
            case NotificationDialog.MessageType.Critical:
                return "#F44336"  // 红色
            case NotificationDialog.MessageType.Fatal:
                return "#B71C1C"  // 深红色
            case NotificationDialog.MessageType.Success:
                return "#4CAF50"  // 绿色
            default:
                return "#9E9E9E"  // 灰色
        }
    }
    
    /**
     * @brief 根据消息类型获取图标
     */
    function getTypeIcon() {
        switch(messageType) {
            case NotificationDialog.MessageType.Info:
                return "i"
            case NotificationDialog.MessageType.Warning:
                return "!"
            case NotificationDialog.MessageType.Error:
            case NotificationDialog.MessageType.Critical:
            case NotificationDialog.MessageType.Fatal:
                return "✕"
            case NotificationDialog.MessageType.Success:
                return "✓"
            default:
                return "?"
        }
    }
}