#pragma once

#include <QString>
#include <QLoggingCategory>
#include "../../common/types/CoreTypes.h"

namespace RCS {

// LogLevel 已在 CoreTypes.h 中定义

/**
 * @brief 日志类别枚举
 */
enum class LogCategory {
    System = 0,     // 系统日志
    Application,    // 应用程序日志
    Network,        // 网络日志
    Device,         // 设备日志
    User,           // 用户操作日志
    Security,       // 安全日志
    Performance,    // 性能日志
    Debug           // 调试日志
};

/**
 * @brief 日志输出目标
 */
enum class LogTarget {
    Console = 0x01,     // 控制台输出
    File = 0x02,        // 文件输出
    Network = 0x04,     // 网络输出
    Database = 0x08,    // 数据库输出
    All = 0xFF          // 所有输出
};
Q_DECLARE_FLAGS(LogTargets, LogTarget)

/**
 * @brief 日志工具类
 */
class LogUtils {
public:
    /**
     * @brief 将日志级别转换为字符串
     * @param level 日志级别
     * @return 字符串表示
     */
    static QString levelToString(LogLevel level);
    
    /**
     * @brief 将字符串转换为日志级别
     * @param levelStr 字符串
     * @return 日志级别
     */
    static LogLevel stringToLevel(const QString& levelStr);
    
    /**
     * @brief 将日志类别转换为字符串
     * @param category 日志类别
     * @return 字符串表示
     */
    static QString categoryToString(LogCategory category);
    
    /**
     * @brief 将字符串转换为日志类别
     * @param categoryStr 字符串
     * @return 日志类别
     */
    static LogCategory stringToCategory(const QString& categoryStr);
    
    /**
     * @brief 将日志输出目标转换为字符串
     * @param target 输出目标
     * @return 字符串表示
     */
    static QString targetToString(LogTarget target);
    
    /**
     * @brief 将字符串转换为日志输出目标
     * @param targetStr 字符串
     * @return 输出目标
     */
    static LogTarget stringToTarget(const QString& targetStr);
    
    /**
     * @brief 获取当前时间戳字符串
     * @param format 时间格式
     * @return 时间戳字符串
     */
    static QString getCurrentTimestamp(const QString& format = "yyyy-MM-dd hh:mm:ss.zzz");
    
    /**
     * @brief 格式化日志消息
     * @param level 日志级别
     * @param category 日志类别
     * @param message 消息内容
     * @param pattern 格式模式
     * @return 格式化后的消息
     */
    static QString formatMessage(LogLevel level, LogCategory category, 
                               const QString& message, const QString& pattern);
};

} // namespace RCS

// LogLevel 的 Q_DECLARE_METATYPE 已在 CoreTypes.h 中声明
Q_DECLARE_METATYPE(RCS::LogCategory)
Q_DECLARE_METATYPE(RCS::LogTarget)
Q_DECLARE_OPERATORS_FOR_FLAGS(RCS::LogTargets)
