pragma Singleton
import QtQuick 2.12

QtObject {
    // 颜色主题
    readonly property color primaryColor: "#2c3e50"
    readonly property color secondaryColor: "#34495e"
    readonly property color accentColor: "#3498db"
    readonly property color backgroundColor: "#ecf0f1"
    readonly property color textColor: "#2c3e50"
    readonly property color lightTextColor: "#7f8c8d"
    readonly property color successColor: "#27ae60"
    readonly property color warningColor: "#f39c12"
    readonly property color errorColor: "#e74c3c"
    
    // 字体大小
    readonly property int smallFontSize: 12
    readonly property int normalFontSize: 14
    readonly property int largeFontSize: 16
    readonly property int titleFontSize: 20
    readonly property int headerFontSize: 24
    
    // 间距
    readonly property int smallSpacing: 4
    readonly property int normalSpacing: 8
    readonly property int largeSpacing: 16
    readonly property int extraLargeSpacing: 24
    
    // 圆角
    readonly property int smallRadius: 4
    readonly property int normalRadius: 8
    readonly property int largeRadius: 12
    
    // 阴影
    readonly property int shadowRadius: 8
    readonly property color shadowColor: "#40000000"
}
