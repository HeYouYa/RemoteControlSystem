pragma Singleton
import QtQuick 2.12

/**
 * SettingsStyle - 设置界面视觉规范
 * 
 * 统一定义设置界面的颜色、字体、间距和圆角规范
 * 
 * Requirements: 7.1, 7.2, 7.3, 7.4
 */
QtObject {
    // ==================== 颜色规范 (Requirements: 7.1, 7.5) ====================
    // 工业控制风格 - 稳重、专业、低调
    
    // 导航栏颜色 - 工业深灰色调
    readonly property color navigationBackground: "#2d3436"      // 工业深灰
    readonly property color navigationSelected: "#353b48"        // 选中态
    readonly property color navigationHover: "#404952"           // 悬停色
    readonly property color headerBarBackground: "#2d3436"       // 顶部栏 - 工业深灰
    
    // 渐变色 - 工业风格使用统一色调，不使用花哨渐变
    readonly property color gradientStart: "#3d5a80"             // 工业蓝灰
    readonly property color gradientEnd: "#3d5a80"               // 保持一致，无渐变
    readonly property color navGradientStart: "#2d3436"          // 导航背景 - 工业深灰
    readonly property color navGradientEnd: "#2d3436"            // 保持一致，无渐变
    readonly property color navItemHoverGradient: "#404952"      // 导航项悬停 - 深灰
    
    // 内容区颜色
    readonly property color contentBackground: "#e8eaed"         // 工业浅灰
    
    // 卡片颜色
    readonly property color cardBackground: "#ffffff"            // 白色
    readonly property color cardBorder: "#dee2e6"                // 浅灰边框
    
    // 表格颜色
    readonly property color tableHeaderBackground: "#e9ecef"     // 浅灰色
    readonly property color tableRowBackground: "#ffffff"        // 白色
    readonly property color tableAlternateRowBackground: "#f8f9fa" // 交替行背景
    readonly property color tableSelectedRowBackground: "#d4edfa"  // 选中行背景
    readonly property color tableHoverRowBackground: "#e8f4fc"     // 悬停行背景
    
    // 主题色 - 工业蓝
    readonly property color primaryColor: "#3d5a80"              // 工业蓝
    readonly property color primaryHoverColor: "#2c4a6e"         // 工业蓝悬停
    
    // 功能色
    readonly property color successColor: "#28a745"              // 绿色
    readonly property color successHoverColor: "#218838"         // 绿色悬停
    readonly property color dangerColor: "#dc3545"               // 红色
    readonly property color dangerHoverColor: "#c82333"          // 红色悬停
    readonly property color secondaryColor: "#6c757d"            // 灰色
    readonly property color secondaryHoverColor: "#5a6268"       // 灰色悬停
    readonly property color disabledColor: "#bdc3c7"             // 禁用色
    
    // 文字颜色
    readonly property color textPrimary: "#2c3e50"               // 深色主文字
    readonly property color textSecondary: "#495057"             // 中灰色次文字
    readonly property color textMuted: "#6c757d"                 // 浅灰色辅助文字
    readonly property color textInput: "#212529"                 // 输入框文字
    readonly property color textWhite: "#ffffff"                 // 白色文字
    
    // 输入框颜色
    readonly property color inputBackground: "#ffffff"           // 输入框背景
    readonly property color inputBorder: "#ced4da"               // 输入框边框
    readonly property color inputFocusBorder: "#3498db"          // 输入框聚焦边框
    
    // 状态指示器颜色
    readonly property color statusConnected: "#28a745"           // 已连接 - 绿色
    readonly property color statusDisconnected: "#dc3545"        // 未连接 - 红色
    
    // ==================== 字体规范 (Requirements: 7.2) ====================
    
    // 页面标题
    readonly property int pageTitleSize: 28
    readonly property bool pageTitleBold: true
    
    // 卡片标题
    readonly property int cardTitleSize: 22
    readonly property bool cardTitleBold: true
    
    // 表头文字
    readonly property int tableHeaderSize: 18
    readonly property bool tableHeaderBold: true
    
    // 标签文字
    readonly property int labelSize: 18
    readonly property bool labelBold: false
    
    // 输入文字
    readonly property int inputSize: 15
    readonly property bool inputBold: false
    
    // 辅助文字
    readonly property int helperSize: 18
    readonly property bool helperBold: false
    
    // 按钮文字
    readonly property int buttonTextSize: 15
    readonly property bool buttonTextBold: true
    
    // 导航文字
    readonly property int navTextSize: 18
    readonly property bool navTextBold: false
    
    // 图标大小
    readonly property int iconSize: 20
    readonly property int navIconSize: 20
    
    // ==================== 间距规范 (Requirements: 7.3) ====================
    
    // 页面内边距
    readonly property int pageMargin: 12
    
    // 卡片内边距
    readonly property int cardPadding: 12
    
    // 卡片间距
    readonly property int cardSpacing: 8
    
    // 元素间距
    readonly property int elementSpacing: 8
    
    // 行间距
    readonly property int rowSpacing: 8
    
    // 列间距
    readonly property int columnSpacing: 12
    
    // ==================== 尺寸规范 ====================
    
    // 表格行高
    readonly property int tableRowHeight: 36
    
    // 表头行高
    readonly property int tableHeaderHeight: 32
    
    // 按钮高度
    readonly property int buttonHeight: 30
    
    // 小按钮高度
    readonly property int smallButtonHeight: 30
    
    // 输入框高度
    readonly property int inputHeight: 28
    
    // 导航项高度
    readonly property int navItemHeight: 56
    
    // 导航栏宽度
    readonly property int navWidth: 210
    
    // 顶部栏高度
    readonly property int headerHeight: 60
    
    // 底部操作栏高度
    readonly property int footerHeight: 50
    
    // 卡片标题栏高度
    readonly property int cardHeaderHeight: 32
    
    // ==================== 圆角规范 (Requirements: 7.4) ====================
    
    // 卡片圆角
    readonly property int cardRadius: 6
    
    // 按钮圆角
    readonly property int buttonRadius: 4
    
    // 输入框圆角
    readonly property int inputRadius: 3
    
    // 状态指示器圆角（圆形）
    readonly property int statusIndicatorRadius: 4
    
    // 表格圆角
    readonly property int tableRadius: 4
    
    // 导航选中指示条宽度
    readonly property int navIndicatorWidth: 4
}
