#include "LogService.h"
#include "../../application/security/PermissionManager.h"
#include "../../events/LogEvents.h"
#include <QMutexLocker>
#include <QDebug>
#include <QUuid>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QTextStream>
#include "../../core/state/StateStore.h"

namespace RCS {

LogService::LogService(QObject* parent)
    : QObject(parent)
    , m_repository(nullptr)
    , m_eventBus(nullptr)
    , m_permissionManager(nullptr)
    , m_initialized(false)
{
    qDebug() << "LogService构造函数";
}

LogService::~LogService()
{
    shutdown();
}

bool LogService::initialize()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_initialized) {
        qWarning() << "LogService已经初始化";
        return true;
    }
    
    qInfo() << "初始化LogService";
    
    if (!m_repository) {
        qCritical() << "LogRepository未设置";
        return false;
    }
    
    // 初始化日志分类的角色要求
    initializeCategoryRoles();
    
    m_initialized = true;
    qInfo() << "LogService初始化成功";
    // 发布当前状态
    if (m_stateStore) {
        QVariantMap state; state["initialized"] = true; state["repositoryReady"] = (m_repository != nullptr); state["lastUpdate"] = QDateTime::currentDateTime();
        m_stateStore->updateDeviceState("log", state);
    }
    return true;
}

void LogService::shutdown()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_initialized) {
        return;
    }
    
    qInfo() << "关闭LogService";
    m_initialized = false;
    if (m_stateStore) {
        QVariantMap state; state["initialized"] = false; state["repositoryReady"] = (m_repository != nullptr); state["lastUpdate"] = QDateTime::currentDateTime();
        m_stateStore->updateDeviceState("log", state);
    }
}

void LogService::setLogRepository(LogRepository* repository)
{
    m_repository = repository;
    qDebug() << "LogService: LogRepository已注入";
}

void LogService::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    qDebug() << "LogService: EventBus已注入";
}

void LogService::setPermissionManager(PermissionManager* permissionManager)
{
    m_permissionManager = permissionManager;
    qDebug() << "LogService: PermissionManager已注入";
}

void LogService::initializeCategoryRoles()
{
    // 设置各种日志类型的最小角色要求
    m_categoryMinRole[LogCategory::System] = UserRole::Engineer;
    m_categoryMinRole[LogCategory::Application] = UserRole::Operator;
    m_categoryMinRole[LogCategory::Network] = UserRole::Engineer;
    m_categoryMinRole[LogCategory::Device] = UserRole::Operator;
    m_categoryMinRole[LogCategory::User] = UserRole::Operator;
    m_categoryMinRole[LogCategory::Security] = UserRole::Developer;
    m_categoryMinRole[LogCategory::Performance] = UserRole::Engineer;
    m_categoryMinRole[LogCategory::Debug] = UserRole::Engineer;
    
    qDebug() << "LogService: 日志分类角色要求初始化完成";
}

// ==================== 日志记录方法 ====================

void LogService::logSystem(LogLevel level, LogCategory category,
                           const QString& message,
                           const QString& details,
                           const QString& userId)
{
    if (!m_initialized || !m_repository) {
        return;
    }
    
    LogEntry entry;
    entry.logId = generateUuid();
    entry.level = level;
    entry.category = category;
    entry.message = message;
    entry.details = details;
    entry.timestamp = QDateTime::currentDateTime();
    entry.userId = userId;
    
    // 保存到数据库
    if (m_repository->saveSystemLog(entry)) {
        // 发布事件
        QVariantMap data;
        data["logId"] = entry.logId;
        data["category"] = static_cast<int>(category);
        data["level"] = static_cast<int>(level);
        data["message"] = message;
        publishLogEvent("SYSTEM_LOG_WRITTEN", data);
        
        emit logWritten("system", message);
    }
}

void LogService::logOperation(const QString& userId,
                              const QString& operationType,
                              const QString& operationTarget,
                              const QString& result,
                              const QString& message,
                              int durationMs)
{
    if (!m_initialized || !m_repository) {
        return;
    }
    
    OperationLog log;
    log.logId = generateUuid();
    log.userId = userId;
    log.operationType = operationType;
    log.operationTarget = operationTarget;
    log.operationResult = result;
    log.resultMessage = message;
    log.timestamp = QDateTime::currentDateTime();
    log.durationMs = durationMs;
    
    // 保存到数据库
    if (m_repository->saveOperationLog(log)) {
        // 发布事件
        QVariantMap data;
        data["logId"] = log.logId;
        data["userId"] = userId;
        data["operationType"] = operationType;
        data["result"] = result;
        publishLogEvent("OPERATION_LOG_WRITTEN", data);
        
        emit logWritten("operation", message);
    }
}

void LogService::logSecurity(const QString& eventType,
                             LogLevel severity,
                             const QString& userId,
                             const QString& message,
                             const QString& details)
{
    if (!m_initialized || !m_repository) {
        return;
    }
    
    SecurityLog log;
    log.logId = generateUuid();
    log.eventType = eventType;
    log.severity = severity;
    log.userId = userId;
    log.details = details;
    log.timestamp = QDateTime::currentDateTime();
    log.resolved = false;
    
    // 保存到数据库
    if (m_repository->saveSecurityLog(log)) {
        // 发布事件
        QVariantMap data;
        data["logId"] = log.logId;
        data["eventType"] = eventType;
        data["severity"] = static_cast<int>(severity);
        data["userId"] = userId;
        publishLogEvent("SECURITY_LOG_WRITTEN", data);
        
        emit logWritten("security", message);
    }
}

void LogService::logDevice(const QString& deviceId,
                           const QString& deviceType,
                           const QString& eventType,
                           LogLevel level,
                           const QString& message,
                           const QString& userId)
{
    if (!m_initialized || !m_repository) {
        return;
    }
    
    DeviceLog log;
    log.logId = generateUuid();
    log.deviceId = deviceId;
    log.deviceType = deviceType;
    log.eventType = eventType;
    log.level = level;
    log.message = message;
    log.timestamp = QDateTime::currentDateTime();
    log.userId = userId;
    
    // 保存到数据库
    if (m_repository->saveDeviceLog(log)) {
        emit logWritten("device", message);
    }
}

void LogService::logNetwork(const QString& connectionType,
                            const QString& eventType,
                            LogLevel level,
                            const QString& message,
                            qint64 bytesSent,
                            qint64 bytesReceived)
{
    if (!m_initialized || !m_repository) {
        return;
    }
    
    NetworkLog log;
    log.logId = generateUuid();
    log.connectionType = connectionType;
    log.eventType = eventType;
    log.level = level;
    log.message = message;
    log.timestamp = QDateTime::currentDateTime();
    log.bytesSent = bytesSent;
    log.bytesReceived = bytesReceived;
    
    // 保存到数据库
    if (m_repository->saveNetworkLog(log)) {
        emit logWritten("network", message);
    }
}

void LogService::logPerformance(const QString& metricType,
                                const QString& metricName,
                                double metricValue,
                                const QString& metricUnit)
{
    if (!m_initialized || !m_repository) {
        return;
    }
    
    PerformanceLog log;
    log.logId = generateUuid();
    log.metricType = metricType;
    log.metricName = metricName;
    log.metricValue = metricValue;
    log.metricUnit = metricUnit;
    log.level = LogLevel::Info;
    log.timestamp = QDateTime::currentDateTime();
    
    // 保存到数据库
    m_repository->savePerformanceLog(log);
}

// ==================== 日志查询方法（包含权限检查）====================

QList<LogEntry> LogService::querySystemLogs(const QString& requestUserId,
                                            LogCategory category,
                                            const QDateTime& startTime,
                                            const QDateTime& endTime,
                                            LogLevel minLevel,
                                            int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<LogEntry> results;
    
    if (!m_initialized || !m_repository) {
        return results;
    }
    
    // 权限检查
    if (!canAccessLogCategory(requestUserId, category)) {
        QString reason = QString("用户 %1 无权访问日志分类: %2")
            .arg(requestUserId)
            .arg(static_cast<int>(category));
        qWarning() << reason;
        emit permissionDenied(requestUserId, reason);
        return results;
    }
    
    // 执行查询
    results = m_repository->querySystemLogs(category, startTime, endTime, minLevel, limit);
    
    qDebug() << "查询系统日志完成，返回" << results.size() << "条记录";
    return results;
}

QList<OperationLog> LogService::queryOperationLogs(const QString& requestUserId,
                                                   const QString& targetUserId,
                                                   const QDateTime& startTime,
                                                   const QDateTime& endTime,
                                                   int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<OperationLog> results;
    
    if (!m_initialized || !m_repository) {
        return results;
    }
    
    // 权限检查
    if (!canAccessLogCategory(requestUserId, LogCategory::User)) {
        QString reason = QString("用户 %1 无权访问操作日志").arg(requestUserId);
        qWarning() << reason;
        emit permissionDenied(requestUserId, reason);
        return results;
    }
    
    // 检查是否可以查看其他用户的操作日志
    if (!targetUserId.isEmpty() && targetUserId != requestUserId) {
        if (!canViewUserOperations(requestUserId, targetUserId)) {
            QString reason = QString("用户 %1 无权查看用户 %2 的操作日志")
                .arg(requestUserId).arg(targetUserId);
            qWarning() << reason;
            emit permissionDenied(requestUserId, reason);
            return results;
        }
    }
    
    // 执行查询
    results = m_repository->queryOperationLogs(targetUserId, startTime, endTime, limit);
    
    qDebug() << "查询操作日志完成，返回" << results.size() << "条记录";
    return results;
}

QList<SecurityLog> LogService::querySecurityLogs(const QString& requestUserId,
                                                 const QDateTime& startTime,
                                                 const QDateTime& endTime,
                                                 int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<SecurityLog> results;
    
    if (!m_initialized || !m_repository) {
        return results;
    }
    
    // 安全日志只有Developer可以访问
    if (!canAccessLogCategory(requestUserId, LogCategory::Security)) {
        QString reason = QString("用户 %1 无权访问安全日志").arg(requestUserId);
        qWarning() << reason;
        emit permissionDenied(requestUserId, reason);
        return results;
    }
    
    // 执行查询
    results = m_repository->querySecurityLogs(QString(), startTime, endTime, limit);
    
    qDebug() << "查询安全日志完成，返回" << results.size() << "条记录";
    return results;
}

QList<DeviceLog> LogService::queryDeviceLogs(const QString& requestUserId,
                                             const QString& deviceId,
                                             const QDateTime& startTime,
                                             const QDateTime& endTime,
                                             int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<DeviceLog> results;
    
    if (!m_initialized || !m_repository) {
        return results;
    }
    
    // 权限检查
    if (!canAccessLogCategory(requestUserId, LogCategory::Device)) {
        QString reason = QString("用户 %1 无权访问设备日志").arg(requestUserId);
        qWarning() << reason;
        emit permissionDenied(requestUserId, reason);
        return results;
    }
    
    // 执行查询
    results = m_repository->queryDeviceLogs(deviceId, startTime, endTime, limit);
    
    qDebug() << "查询设备日志完成，返回" << results.size() << "条记录";
    return results;
}

QList<NetworkLog> LogService::queryNetworkLogs(const QString& requestUserId,
                                               const QString& connectionType,
                                               const QDateTime& startTime,
                                               const QDateTime& endTime,
                                               int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<NetworkLog> results;
    
    if (!m_initialized || !m_repository) {
        return results;
    }
    
    // 权限检查
    if (!canAccessLogCategory(requestUserId, LogCategory::Network)) {
        QString reason = QString("用户 %1 无权访问网络日志").arg(requestUserId);
        qWarning() << reason;
        emit permissionDenied(requestUserId, reason);
        return results;
    }
    
    // 执行查询
    results = m_repository->queryNetworkLogs(connectionType, startTime, endTime, limit);
    
    qDebug() << "查询网络日志完成，返回" << results.size() << "条记录";
    return results;
}

QList<PerformanceLog> LogService::queryPerformanceLogs(const QString& requestUserId,
                                                       const QString& metricType,
                                                       const QDateTime& startTime,
                                                       const QDateTime& endTime,
                                                       int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<PerformanceLog> results;
    
    if (!m_initialized || !m_repository) {
        return results;
    }
    
    // 权限检查
    if (!canAccessLogCategory(requestUserId, LogCategory::Performance)) {
        QString reason = QString("用户 %1 无权访问性能日志").arg(requestUserId);
        qWarning() << reason;
        emit permissionDenied(requestUserId, reason);
        return results;
    }
    
    // 执行查询
    results = m_repository->queryPerformanceLogs(metricType, startTime, endTime, limit);
    
    qDebug() << "查询性能日志完成，返回" << results.size() << "条记录";
    return results;
}

// ==================== 统计方法 ====================

LogStatistics LogService::getLogStatistics(const QString& requestUserId,
                                          const QString& logType,
                                          const QDateTime& startTime,
                                          const QDateTime& endTime)
{
    QMutexLocker locker(&m_mutex);
    LogStatistics stats;
    
    if (!m_initialized || !m_repository) {
        return stats;
    }
    
    // 根据日志类型确定分类
    LogCategory category = LogCategory::System;
    if (logType == "system") category = LogCategory::System;
    else if (logType == "operation") category = LogCategory::User;
    else if (logType == "security") category = LogCategory::Security;
    else if (logType == "device") category = LogCategory::Device;
    else if (logType == "network") category = LogCategory::Network;
    else if (logType == "performance") category = LogCategory::Performance;
    
    // 权限检查
    if (!canAccessLogCategory(requestUserId, category)) {
        QString reason = QString("用户 %1 无权访问日志统计").arg(requestUserId);
        qWarning() << reason;
        emit permissionDenied(requestUserId, reason);
        return stats;
    }
    
    // 执行查询
    stats = m_repository->getLogStatistics(logType, startTime, endTime);
    
    return stats;
}

QVariantMap LogService::getUserOperationStatistics(const QString& requestUserId,
                                                   const QString& targetUserId,
                                                   const QDateTime& startTime,
                                                   const QDateTime& endTime)
{
    QMutexLocker locker(&m_mutex);
    QVariantMap stats;
    
    if (!m_initialized || !m_repository) {
        return stats;
    }
    
    // 权限检查
    if (targetUserId != requestUserId) {
        if (!canViewUserOperations(requestUserId, targetUserId)) {
            QString reason = QString("用户 %1 无权查看用户 %2 的统计信息")
                .arg(requestUserId).arg(targetUserId);
            qWarning() << reason;
            emit permissionDenied(requestUserId, reason);
            return stats;
        }
    }
    
    // 查询操作日志
    QList<OperationLog> logs = m_repository->queryOperationLogs(targetUserId, startTime, endTime, 10000);
    
    // 统计
    int totalOperations = logs.size();
    int successCount = 0;
    int failureCount = 0;
    QMap<QString, int> operationTypeCounts;
    
    for (const OperationLog& log : logs) {
        if (log.operationResult == "success") {
            successCount++;
        } else if (log.operationResult == "failure") {
            failureCount++;
        }
        operationTypeCounts[log.operationType]++;
    }
    
    stats["totalOperations"] = totalOperations;
    stats["successCount"] = successCount;
    stats["failureCount"] = failureCount;
    stats["successRate"] = totalOperations > 0 ? (double)successCount / totalOperations * 100.0 : 0.0;
    
    // 转换QMap到QVariantMap
    QVariantMap typeCountsMap;
    for (auto it = operationTypeCounts.begin(); it != operationTypeCounts.end(); ++it) {
        typeCountsMap[it.key()] = it.value();
    }
    stats["operationTypeCounts"] = typeCountsMap;
    
    return stats;
}

// ==================== 导出方法 ====================

bool LogService::exportLogsToFile(const QString& requestUserId,
                                  const QString& logType,
                                  const QString& filePath,
                                  const QDateTime& startTime,
                                  const QDateTime& endTime)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_initialized) {
        return false;
    }
    
    // 根据日志类型确定分类
    LogCategory category = LogCategory::System;
    if (logType == "system") category = LogCategory::System;
    else if (logType == "operation") category = LogCategory::User;
    else if (logType == "security") category = LogCategory::Security;
    else if (logType == "device") category = LogCategory::Device;
    else if (logType == "network") category = LogCategory::Network;
    else if (logType == "performance") category = LogCategory::Performance;
    
    // 权限检查
    if (!canAccessLogCategory(requestUserId, category)) {
        QString reason = QString("用户 %1 无权导出日志").arg(requestUserId);
        qWarning() << reason;
        emit permissionDenied(requestUserId, reason);
        return false;
    }
    
    // 打开文件
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qWarning() << "无法打开文件:" << filePath;
        return false;
    }
    
    QTextStream out(&file);
    out.setCodec("UTF-8");
    
    // 写入文件头
    out << "=== " << logType << " 日志导出 ===" << Qt::endl;
    out << "导出时间: " << QDateTime::currentDateTime().toString(Qt::ISODate) << Qt::endl;
    out << "时间范围: " << startTime.toString(Qt::ISODate) << " ~ " << endTime.toString(Qt::ISODate) << Qt::endl;
    out << "========================================" << Qt::endl << Qt::endl;
    
    // 根据logType查询并写入日志内容
    int logCount = 0;
    
    if (logType == "system") {
        // 查询系统日志
        QList<LogEntry> logs = m_repository->querySystemLogs(category, startTime, endTime, LogLevel::Trace, 10000);
        logCount = logs.size();
        
        for (const auto& log : logs) {
            out << "[" << log.timestamp.toString(Qt::ISODate) << "] ";
            out << "[" << logLevelToString(log.level) << "] ";
            out << "[" << logCategoryToString(log.category) << "] ";
            out << log.message;
            if (!log.details.isEmpty()) {
                out << " | " << log.details;
            }
            out << Qt::endl;
        }
    }
    else if (logType == "operation") {
        // 查询操作日志
        QList<OperationLog> logs = m_repository->queryOperationLogs("", startTime, endTime, 10000);
        logCount = logs.size();
        
        for (const auto& log : logs) {
            out << "[" << log.timestamp.toString(Qt::ISODate) << "] ";
            out << "[" << log.userId << "] ";
            out << "[" << log.operationType << "] ";
            out << log.operationTarget << " - " << log.operationResult;
            if (!log.resultMessage.isEmpty()) {
                out << " | " << log.resultMessage;
            }
            out << Qt::endl;
        }
    }
    else if (logType == "security") {
        // 查询安全日志
        QList<SecurityLog> logs = m_repository->querySecurityLogs("", startTime, endTime, 10000);
        logCount = logs.size();
        
        for (const auto& log : logs) {
            out << "[" << log.timestamp.toString(Qt::ISODate) << "] ";
            out << "[" << logLevelToString(log.severity) << "] ";
            out << "[" << log.eventType << "] ";
            out << "User: " << log.userId;
            if (!log.targetUserId.isEmpty()) {
                out << " -> " << log.targetUserId;
            }
            if (!log.details.isEmpty()) {
                out << " | " << log.details;
            }
            out << Qt::endl;
        }
    }
    else if (logType == "device") {
        // 查询设备日志
        QList<DeviceLog> logs = m_repository->queryDeviceLogsByType("", startTime, endTime, 10000);
        logCount = logs.size();
        
        for (const auto& log : logs) {
            out << "[" << log.timestamp.toString(Qt::ISODate) << "] ";
            out << "[" << logLevelToString(log.level) << "] ";
            out << "[" << log.deviceType << "/" << log.deviceId << "] ";
            out << log.eventType << " - " << log.message;
            if (!log.details.isEmpty()) {
                out << " | " << log.details;
            }
            out << Qt::endl;
        }
    }
    else if (logType == "network") {
        // 查询网络日志
        QList<NetworkLog> logs = m_repository->queryNetworkLogs("", startTime, endTime, 10000);
        logCount = logs.size();
        
        for (const auto& log : logs) {
            out << "[" << log.timestamp.toString(Qt::ISODate) << "] ";
            out << "[" << logLevelToString(log.level) << "] ";
            out << "[" << log.connectionType << "] ";
            out << log.eventType << " - " << log.message;
            if (log.bytesSent > 0 || log.bytesReceived > 0) {
                out << " | Sent: " << log.bytesSent << "B, Recv: " << log.bytesReceived << "B";
            }
            out << Qt::endl;
        }
    }
    else if (logType == "performance") {
        // 查询性能日志
        QList<PerformanceLog> logs = m_repository->queryPerformanceLogs("", startTime, endTime, 10000);
        logCount = logs.size();
        
        for (const auto& log : logs) {
            out << "[" << log.timestamp.toString(Qt::ISODate) << "] ";
            out << "[" << logLevelToString(log.level) << "] ";
            out << "[" << log.metricType << "/" << log.metricName << "] ";
            out << log.metricValue << " " << log.metricUnit;
            if (!log.message.isEmpty()) {
                out << " | " << log.message;
            }
            out << Qt::endl;
        }
    }
    
    // 写入统计信息
    out << Qt::endl << "========================================" << Qt::endl;
    out << "总计导出 " << logCount << " 条日志" << Qt::endl;
    
    file.close();
    qInfo() << "日志导出成功:" << filePath << "，共" << logCount << "条记录";
    
    // 发布日志导出事件
    QVariantMap eventData;
    eventData["logType"] = logType;
    eventData["filePath"] = filePath;
    eventData["recordCount"] = logCount;
    eventData["success"] = true;
    publishLogEvent("LOG_EXPORTED", eventData);
    
    return true;
}

// ==================== 维护方法 ====================

int LogService::cleanupOldLogs(const QString& logType, const QDateTime& beforeDate)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_initialized || !m_repository) {
        return 0;
    }
    
    int deletedCount = m_repository->cleanupOldLogs(logType, beforeDate);
    
    qInfo() << "清理" << logType << "旧日志，删除" << deletedCount << "条记录";
    
    // 发布日志清理事件
    if (deletedCount > 0) {
        QVariantMap eventData;
        eventData["logType"] = logType;
        eventData["deletedCount"] = deletedCount;
        publishLogEvent("LOG_CLEANED_UP", eventData);
    }
    
    // 更新状态
    if (m_stateStore) {
        QVariantMap state; state["initialized"] = m_initialized; state["repositoryReady"] = (m_repository != nullptr); state["lastCleanupDeleted"] = deletedCount; state["lastUpdate"] = QDateTime::currentDateTime();
        m_stateStore->updateDeviceState("log", state);
    }
    
    return deletedCount;
}

bool LogService::reloadLogConfigs()
{
    QMutexLocker locker(&m_mutex);
    if (!m_initialized) {
        return false;
    }
    qDebug() << "[LogService] reloadLogConfigs";
    if (m_stateStore) {
        // 读取应用配置中的日志策略（若存在），并同步到状态
        QVariantMap appState = m_stateStore->getState();
        QVariantMap appCfg = appState.value("application").toMap();
        QVariantMap logCfg = appCfg.value("log").toMap();

        QString level = logCfg.value("level", "INFO").toString();
        QVariantMap rotation = logCfg.value("rotation").toMap();
        qlonglong maxSize = rotation.value("maxSizeBytes", 10*1024*1024).toLongLong();
        int maxFiles = rotation.value("maxFiles", 5).toInt();

        QVariantMap state;
        state["initialized"] = m_initialized;
        state["repositoryReady"] = (m_repository != nullptr);
        state["lastUpdate"] = QDateTime::currentDateTime();
        state["policy.level"] = level;
        state["policy.rotation.maxSizeBytes"] = static_cast<qlonglong>(maxSize);
        state["policy.rotation.maxFiles"] = maxFiles;
        m_stateStore->updateDeviceState("log", state);
    }
    return true;
}

void LogService::requestStatePublish()
{
    if (!m_stateStore) return;
    QVariantMap state;
    // 兼容某些场景初始化早于UI绑定，确保repository就绪时也视为已初始化
    state["initialized"] = (m_initialized || (m_repository != nullptr));
    state["repositoryReady"] = (m_repository != nullptr);
    state["lastUpdate"] = QDateTime::currentDateTime();
    m_stateStore->updateDeviceState("log", state);
}

// ==================== 权限检查（内部方法）====================

bool LogService::canAccessLogCategory(const QString& userId, LogCategory category)
{
    if (userId.isEmpty()) {
        return false;
    }
    
    UserRole userRole = getUserRole(userId);
    UserRole requiredRole = m_categoryMinRole.value(category, UserRole::Developer);
    
    // 检查用户角色是否满足要求
    if (static_cast<int>(userRole) < static_cast<int>(requiredRole)) {
        return false;
    }
    
    // 安全日志只有Developer可以访问
    if (category == LogCategory::Security && userRole != UserRole::Developer) {
        return false;
    }
    
    return true;
}

bool LogService::canViewUserOperations(const QString& viewerId, const QString& targetUserId)
{
    // 用户可以查看自己的操作日志
    if (viewerId == targetUserId) {
        return true;
    }
    
    // Engineer及以上可以查看所有用户的操作日志
    UserRole viewerRole = getUserRole(viewerId);
    if (static_cast<int>(viewerRole) >= static_cast<int>(UserRole::Engineer)) {
        return true;
    }
    
    return false;
}

UserRole LogService::getUserRole(const QString& userId)
{
    if (!m_permissionManager) {
        qWarning() << "PermissionManager未设置";
        return UserRole::Operator; // 默认最低权限
    }
    
    // 检查是否是当前用户
    UserInfo currentUser = m_permissionManager->getCurrentUser();
    if (currentUser.userId == userId) {
        return currentUser.role;
    }
    
    // TODO: 通过UserService查询其他用户的角色
    // 暂时返回Operator
    qWarning() << "无法查询用户" << userId << "的角色，返回默认值Operator";
    return UserRole::Operator;
}

// ==================== 辅助方法 ====================

QString LogService::generateUuid() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString LogService::logLevelToString(LogLevel level) const
{
    switch (level) {
        case LogLevel::Trace:    return "TRACE";
        case LogLevel::Debug:    return "DEBUG";
        case LogLevel::Info:     return "INFO";
        case LogLevel::Warning:  return "WARNING";
        case LogLevel::Critical: return "CRITICAL";
        case LogLevel::Fatal:    return "FATAL";
        default:                 return "UNKNOWN";
    }
}

QString LogService::logCategoryToString(LogCategory category) const
{
    switch (category) {
        case LogCategory::System:      return "System";
        case LogCategory::Application: return "Application";
        case LogCategory::Network:     return "Network";
        case LogCategory::Device:      return "Device";
        case LogCategory::User:        return "User";
        case LogCategory::Security:    return "Security";
        case LogCategory::Performance: return "Performance";
        case LogCategory::Debug:       return "Debug";
        default:                       return "Unknown";
    }
}

void LogService::publishLogEvent(const QString& eventType, const QVariantMap& data)
{
    if (!m_eventBus) {
        return;
    }
    
    // 根据事件类型创建不同的事件对象
    std::shared_ptr<IEvent> event;
    
    if (eventType == "LOG_RECORDED") {
        event = std::make_shared<LogRecordedEvent>(
            data.value("logType").toString(),
            data.value("level").toString(),
            data.value("message").toString(),
            data.value("userId").toString()
        );
    }
    else if (eventType == "LOG_EXPORTED") {
        event = std::make_shared<LogExportedEvent>(
            data.value("logType").toString(),
            data.value("filePath").toString(),
            data.value("recordCount").toInt(),
            data.value("success").toBool()
        );
    }
    else if (eventType == "LOG_CLEANED_UP") {
        event = std::make_shared<LogCleanedUpEvent>(
            data.value("logType").toString(),
            data.value("deletedCount").toInt()
        );
    }
    
    if (event) {
        m_eventBus->publish(event);
        qDebug() << "[LogService] 发布事件:" << eventType;
    }
}

} // namespace RCS

