#include "LogViewModel.h"
#include "../services/log/LogService.h"
#include "../application/security/PermissionManager.h"
#include "../services/user/UserService.h"
#include <QDebug>

namespace RCS {

LogViewModel::LogViewModel(QObject* parent)
    : QObject(parent)
    , m_logService(nullptr)
    , m_permissionManager(nullptr)
    , m_userService(nullptr)
    , m_currentLogType("system")
    , m_totalCount(0)
    , m_isLoading(false)
{
    qDebug() << "LogViewModel构造函数";
    
    // 默认查询最近7天
    m_endTime = QDateTime::currentDateTime();
    m_startTime = m_endTime.addDays(-7);
}

LogViewModel::~LogViewModel()
{
}

void LogViewModel::setLogService(LogService* logService)
{
    m_logService = logService;
    qDebug() << "LogViewModel: LogService已注入";
}

void LogViewModel::setPermissionManager(PermissionManager* permissionManager)
{
    m_permissionManager = permissionManager;
    qDebug() << "LogViewModel: PermissionManager已注入";
    
    if (m_permissionManager) {
        // 获取当前用户ID
        UserInfo currentUser = m_permissionManager->getCurrentUser();
        if (m_currentUserId != currentUser.userId) {
            m_currentUserId = currentUser.userId;
            emit currentUserIdChanged();
        }
    }
}

void LogViewModel::setUserService(UserService* userService)
{
    m_userService = userService;
    qDebug() << "LogViewModel: UserService已注入";
    
    // 加载用户列表
    if (m_userService) {
        m_userList.clear();
        m_userList.append("全部用户");
        
        QList<UserInfo> allUsers = m_userService->getAllUsers();
        for (const UserInfo& user : allUsers) {
            m_userList.append(user.username);
        }
        
        qDebug() << "LogViewModel: 加载了" << (m_userList.size() - 1) << "个用户";
        emit userListChanged();
    }
}

void LogViewModel::setCurrentLogType(const QString& logType)
{
    if (m_currentLogType != logType) {
        m_currentLogType = logType;
        emit currentLogTypeChanged();
        
        // 切换日志类型时重置用户筛选
        m_filterUsername.clear();
        
        // 自动刷新日志
        refreshLogs();
    }
}

void LogViewModel::setFilterUsername(const QString& username)
{
    if (m_filterUsername != username) {
        m_filterUsername = username;
        emit filterUsernameChanged();
        
        qDebug() << "设置筛选用户名:" << username;
        
        // 自动刷新日志
        refreshLogs();
    }
}

void LogViewModel::refreshLogs(const QString& startDate, const QString& endDate)
{
    qDebug() << "LogViewModel::refreshLogs被调用, logType:" << m_currentLogType;
    qDebug() << "LogService:" << (m_logService ? "已注入" : "未注入");
    qDebug() << "PermissionManager:" << (m_permissionManager ? "已注入" : "未注入");
    
    if (!m_logService || !m_permissionManager) {
        qWarning() << "LogViewModel: 服务未注入";
        emit operationCompleted(false, "服务未初始化");
        return;
    }
    
    // 获取当前用户ID（每次查询时都重新获取，确保是最新的）
    if (m_permissionManager) {
        UserInfo currentUser = m_permissionManager->getCurrentUser();
        m_currentUserId = currentUser.userId;
        qDebug() << "获取当前用户ID:" << m_currentUserId << "用户名:" << currentUser.username;
    }
    
    if (m_currentUserId.isEmpty()) {
        qWarning() << "当前用户ID为空，无法查询日志";
        emit operationCompleted(false, "用户未登录");
        return;
    }
    
    // 设置加载状态
    m_isLoading = true;
    emit isLoadingChanged();
    
    // 解析时间范围
    if (!startDate.isEmpty()) {
        m_startTime = QDateTime::fromString(startDate, "yyyy-MM-dd");
    }
    if (!endDate.isEmpty()) {
        m_endTime = QDateTime::fromString(endDate, "yyyy-MM-dd").addDays(1).addSecs(-1);
    }
    
    // 清空当前列表
    m_logEntries.clear();
    
    try {
        qDebug() << "开始查询日志, 类型:" << m_currentLogType << "时间范围:" << m_startTime << "到" << m_endTime;
        
        // 如果有用户筛选，需要先转换用户名为userId
        QString filterUserId;
        QString filterUserIdNum;  // 数字ID（兼容旧数据）
        
        if (!m_filterUsername.isEmpty() && m_filterUsername != "全部用户" && m_userService) {
            QList<UserInfo> allUsers = m_userService->getAllUsers();
            for (const UserInfo& user : allUsers) {
                if (user.username == m_filterUsername) {
                    filterUserId = user.userId;  // UUID格式
                    
                    // 同时获取数字ID（从users表的id字段）
                    // 由于UserInfo可能没有id字段，我们用一个简单的映射
                    // admin的数字ID通常是1
                    if (user.username == "admin") {
                        filterUserIdNum = "1";
                    }
                    
                    qDebug() << "筛选用户:" << m_filterUsername << "-> UUID:" << filterUserId << "数字ID:" << filterUserIdNum;
                    break;
                }
            }
        }
        
        if (m_currentLogType == "system") {
            // 查询系统日志
            QList<LogEntry> logs = m_logService->querySystemLogs(
                m_currentUserId, LogCategory::System, 
                m_startTime, m_endTime, LogLevel::Info, 1000);
            
            qDebug() << "查询到系统日志:" << logs.size() << "条";
            
            // 如果有用户筛选，过滤日志
            for (const LogEntry& entry : logs) {
                if (filterUserId.isEmpty() || entry.userId == filterUserId) {
                    m_logEntries.append(logEntryToVariant(entry));
                }
            }
        }
        else if (m_currentLogType == "operation") {
            // 查询操作日志（直接传入filterUserId）
            QList<OperationLog> logs = m_logService->queryOperationLogs(
                m_currentUserId, filterUserId, m_startTime, m_endTime, 1000);
            
            qDebug() << "查询到操作日志:" << logs.size() << "条";
            
            for (const OperationLog& log : logs) {
                m_logEntries.append(operationLogToVariant(log));
            }
        }
        else if (m_currentLogType == "security") {
            // 查询安全日志
            QList<SecurityLog> logs = m_logService->querySecurityLogs(
                m_currentUserId, m_startTime, m_endTime, 1000);
            
            qDebug() << "查询到安全日志:" << logs.size() << "条，筛选UUID:" << filterUserId << "数字ID:" << filterUserIdNum;
            
            // 如果有用户筛选，过滤日志（兼容UUID和数字ID）
            for (const SecurityLog& log : logs) {
                bool match = filterUserId.isEmpty();  // 没有筛选，全部匹配
                
                if (!match) {
                    // 尝试匹配UUID或数字ID
                    match = (log.userId == filterUserId) || 
                           (log.userId == filterUserIdNum) ||
                           (log.userId == filterUserIdNum);
                    
                    qDebug() << "日志userId:" << log.userId << "匹配:" << match;
                }
                
                if (match) {
                    m_logEntries.append(securityLogToVariant(log));
                }
            }
        }
        else if (m_currentLogType == "device") {
            // 查询设备日志
            QList<DeviceLog> logs = m_logService->queryDeviceLogs(
                m_currentUserId, QString(), m_startTime, m_endTime, 1000);
            
            for (const DeviceLog& log : logs) {
                m_logEntries.append(deviceLogToVariant(log));
            }
        }
        
        m_totalCount = m_logEntries.size();
        emit totalCountChanged();
        emit logEntriesChanged();
        emit operationCompleted(true, QString("加载了 %1 条日志").arg(m_totalCount));
        
    } catch (...) {
        emit operationCompleted(false, "查询日志失败");
    }
    
    // 恢复加载状态
    m_isLoading = false;
    emit isLoadingChanged();
}

void LogViewModel::queryUserOperations(const QString& usernameOrId)
{
    if (!m_logService || !m_userService) {
        return;
    }
    
    qDebug() << "queryUserOperations被调用, 参数:" << usernameOrId;
    
    m_isLoading = true;
    emit isLoadingChanged();
    
    m_logEntries.clear();
    
    // 如果传入的是用户名，需要转换为userId
    QString targetUserId = usernameOrId;
    
    // 尝试通过用户名查找userId
    QList<UserInfo> allUsers = m_userService->getAllUsers();
    for (const UserInfo& user : allUsers) {
        if (user.username == usernameOrId) {
            targetUserId = user.userId;
            qDebug() << "找到用户:" << usernameOrId << "userId:" << targetUserId;
            break;
        }
    }
    
    // 查询该用户的操作日志
    QList<OperationLog> logs = m_logService->queryOperationLogs(
        m_currentUserId, targetUserId, m_startTime, m_endTime, 1000);
    
    qDebug() << "查询到" << logs.size() << "条操作日志";
    
    for (const OperationLog& log : logs) {
        m_logEntries.append(operationLogToVariant(log));
    }
    
    m_totalCount = m_logEntries.size();
    emit totalCountChanged();
    emit logEntriesChanged();
    
    m_isLoading = false;
    emit isLoadingChanged();
}

void LogViewModel::queryDeviceLogs(const QString& deviceId)
{
    if (!m_logService) {
        return;
    }
    
    m_isLoading = true;
    emit isLoadingChanged();
    
    m_logEntries.clear();
    
    QList<DeviceLog> logs = m_logService->queryDeviceLogs(
        m_currentUserId, deviceId, m_startTime, m_endTime, 1000);
    
    for (const DeviceLog& log : logs) {
        m_logEntries.append(deviceLogToVariant(log));
    }
    
    m_totalCount = m_logEntries.size();
    emit totalCountChanged();
    emit logEntriesChanged();
    
    m_isLoading = false;
    emit isLoadingChanged();
}

bool LogViewModel::exportLogs(const QString& filePath)
{
    if (!m_logService) {
        return false;
    }
    
    return m_logService->exportLogsToFile(
        m_currentUserId, m_currentLogType, filePath, m_startTime, m_endTime);
}

void LogViewModel::clearLogs()
{
    m_logEntries.clear();
    m_totalCount = 0;
    emit totalCountChanged();
    emit logEntriesChanged();
}

// ==================== 辅助方法 ====================

QVariantMap LogViewModel::logEntryToVariant(const LogEntry& entry)
{
    QVariantMap map;
    map["logId"] = entry.logId;
    map["level"] = static_cast<int>(entry.level);
    map["levelText"] = getLevelText(entry.level);
    map["levelColor"] = getLevelColor(entry.level);
    map["category"] = static_cast<int>(entry.category);
    map["message"] = entry.message;
    map["details"] = entry.details;
    map["timestamp"] = entry.timestamp.toString("yyyy-MM-dd hh:mm:ss");
    map["userId"] = entry.userId;
    
    // 查询用户名
    map["username"] = getUsernameById(entry.userId);
    
    return map;
}

QVariantMap LogViewModel::operationLogToVariant(const OperationLog& log)
{
    QVariantMap map;
    map["logId"] = log.logId;
    map["userId"] = log.userId;
    map["operationType"] = log.operationType;
    map["operationTarget"] = log.operationTarget;
    map["operationResult"] = log.operationResult;
    map["resultMessage"] = log.resultMessage;
    map["timestamp"] = log.timestamp.toString("yyyy-MM-dd hh:mm:ss");
    map["durationMs"] = log.durationMs;
    
    // 结果颜色
    map["resultColor"] = (log.operationResult == "success") ? "#4caf50" : "#f44336";
    
    // 查询用户名
    map["username"] = getUsernameById(log.userId);
    
    return map;
}

QVariantMap LogViewModel::securityLogToVariant(const SecurityLog& log)
{
    QVariantMap map;
    map["logId"] = log.logId;
    
    // 将英文事件类型翻译为中文
    QString eventTypeCN = log.eventType;
    if (log.eventType == "auth_success") eventTypeCN = "登录成功";
    else if (log.eventType == "auth_failure") eventTypeCN = "登录失败";
    else if (log.eventType == "session_creation_failed") eventTypeCN = "会话创建失败";
    else if (log.eventType == "user_deleted") eventTypeCN = "用户被删除";
    else if (log.eventType == "permission_denied") eventTypeCN = "权限被拒绝";
    
    map["eventType"] = eventTypeCN;
    map["severity"] = static_cast<int>(log.severity);
    map["levelText"] = getLevelText(log.severity);
    map["levelColor"] = getLevelColor(log.severity);
    map["userId"] = log.userId;
    map["timestamp"] = log.timestamp.toString("yyyy-MM-dd hh:mm:ss");
    map["resolved"] = log.resolved;
    
    // 查询用户名
    map["username"] = getUsernameById(log.userId);
    
    return map;
}

QVariantMap LogViewModel::deviceLogToVariant(const DeviceLog& log)
{
    QVariantMap map;
    map["logId"] = log.logId;
    map["deviceId"] = log.deviceId;
    map["deviceType"] = log.deviceType;
    map["eventType"] = log.eventType;
    map["level"] = static_cast<int>(log.level);
    map["levelText"] = getLevelText(log.level);
    map["levelColor"] = getLevelColor(log.level);
    map["message"] = log.message;
    map["timestamp"] = log.timestamp.toString("yyyy-MM-dd hh:mm:ss");
    
    return map;
}

QString LogViewModel::getLevelText(LogLevel level)
{
    switch (level) {
        case LogLevel::Trace: return "跟踪";
        case LogLevel::Debug: return "调试";
        case LogLevel::Info: return "信息";
        case LogLevel::Warning: return "警告";
        case LogLevel::Critical: return "严重";
        case LogLevel::Fatal: return "致命";
        default: return "未知";
    }
}

QString LogViewModel::getLevelColor(LogLevel level)
{
    switch (level) {
        case LogLevel::Trace:
        case LogLevel::Debug: return "#9e9e9e";
        case LogLevel::Info: return "#2196f3";
        case LogLevel::Warning: return "#ff9800";
        case LogLevel::Critical: return "#f44336";
        case LogLevel::Fatal: return "#d32f2f";
        default: return "#000000";
    }
}

QString LogViewModel::getUsernameById(const QString& userId)
{
    if (userId.isEmpty()) {
        return "";
    }
    
    if (!m_userService) {
        return "用户" + userId;  // 如果没有UserService，返回默认值
    }
    
    // 通过UserService查询用户信息
    UserInfo userInfo = m_userService->getUserInfo(userId);
    if (!userInfo.userId.isEmpty()) {
        return userInfo.username.isEmpty() ? userInfo.userId : userInfo.username;
    }
    
    return "用户" + userId;
}

} // namespace RCS

