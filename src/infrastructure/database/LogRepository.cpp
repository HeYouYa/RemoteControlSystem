#include "LogRepository.h"
#include "DatabaseUtils.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QMutexLocker>
#include <QDebug>
#include <QFile>
#include <QTextStream>
#include <QFileInfo>
#include <QUuid>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCoreApplication>

namespace RCS {

LogRepository::LogRepository(QObject* parent)
    : QObject(parent)
    , m_isInitialized(false)
{
    qDebug() << "LogRepository构造函数";
}

LogRepository::~LogRepository()
{
    close();
}

bool LogRepository::initialize(const QString& dbPath)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_isInitialized) {
        qWarning() << "LogRepository已经初始化";
        return true;
    }
    
    qInfo() << "初始化LogRepository，数据库路径:" << dbPath;
    m_dbPath = dbPath;
    
    // 创建数据库连接
    m_database = QSqlDatabase::addDatabase("QSQLITE", "LogConnection");
    m_database.setDatabaseName(dbPath);
    
    if (!m_database.open()) {
        QString error = m_database.lastError().text();
        qCritical() << "无法打开日志数据库:" << error;
        emit databaseError("无法打开日志数据库: " + error);
        return false;
    }
    
    qInfo() << "日志数据库已打开:" << dbPath;
    
    // 检查数据库是否已初始化
    if (!DatabaseUtils::tableExists(m_database, "system_logs")) {
        // 数据库未初始化，需要创建表结构
        qInfo() << "首次运行，初始化日志数据库表结构...";
        
        if (!initializeTables()) {
            qCritical() << "初始化日志数据库表结构失败";
            emit databaseError("初始化日志数据库表结构失败");
            return false;
        }
        
        // 设置数据库版本
        DatabaseUtils::setDatabaseVersion(m_database, 1);
        
        qInfo() << "日志数据库表结构初始化完成";
    } else {
        qInfo() << "日志数据库表结构已存在，跳过初始化";
    }
    
    m_isInitialized = true;
    qInfo() << "LogRepository初始化成功";
    return true;
}

void LogRepository::close()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_database.isOpen()) {
        m_database.close();
        qInfo() << "日志数据库已关闭";
    }
    
    m_isInitialized = false;
}

bool LogRepository::initializeTables()
{
    // 查找SQL Schema文件
    QString schemaPath = ":/database/logs_schema.sql";
    
    // 如果资源文件不存在，尝试从多个可能的位置加载
    if (!QFile::exists(schemaPath)) {
        // 尝试从应用程序相对路径查找
        QStringList tryPaths = {
            "src/infrastructure/database/logs_schema.sql",
            "../../../src/infrastructure/database/logs_schema.sql",  // 从build/debug/bin回到项目根目录
            "../../src/infrastructure/database/logs_schema.sql",
            QCoreApplication::applicationDirPath() + "/../../../src/infrastructure/database/logs_schema.sql"
        };
        
        bool found = false;
        for (const QString& tryPath : tryPaths) {
            if (QFile::exists(tryPath)) {
                schemaPath = tryPath;
                found = true;
                qInfo() << "找到Schema文件:" << schemaPath;
                break;
            }
        }
        
        if (!found) {
            qCritical() << "找不到logs_schema.sql文件，已尝试以下路径:";
            for (const QString& tryPath : tryPaths) {
                qCritical() << "  -" << tryPath;
            }
            return false;
        }
    }
    
    // 使用DatabaseUtils执行SQL文件
    return DatabaseUtils::executeSqlFile(m_database, schemaPath);
}

QString LogRepository::generateUuid() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

// ==================== 系统日志操作 ====================

bool LogRepository::saveSystemLog(const LogEntry& entry)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        qWarning() << "LogRepository未初始化";
        return false;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "INSERT INTO system_logs ("
        "  log_id, level, category, message, details, timestamp, "
        "  source_file, source_line, source_function, user_id, session_id"
        ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"
    );
    
    query.addBindValue(entry.logId.isEmpty() ? generateUuid() : entry.logId);
    query.addBindValue(static_cast<int>(entry.level));
    query.addBindValue(static_cast<int>(entry.category));
    query.addBindValue(entry.message);
    query.addBindValue(entry.details);
    query.addBindValue(entry.timestamp.toString(Qt::ISODate));
    query.addBindValue(entry.sourceFile);
    query.addBindValue(entry.sourceLine);
    query.addBindValue(entry.sourceFunction);
    query.addBindValue(entry.userId);
    query.addBindValue(entry.sessionId);
    
    if (!query.exec()) {
        QString error = query.lastError().text();
        qWarning() << "保存系统日志失败:" << error;
        emit logSaveFailed("保存系统日志失败: " + error);
        return false;
    }
    
    return true;
}

QList<LogEntry> LogRepository::querySystemLogs(LogCategory category,
                                               const QDateTime& startTime,
                                               const QDateTime& endTime,
                                               LogLevel minLevel,
                                               int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<LogEntry> results;
    
    if (!m_isInitialized) {
        return results;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "SELECT log_id, level, category, message, details, timestamp, "
        "       source_file, source_line, source_function, user_id, session_id "
        "FROM system_logs "
        "WHERE category = ? AND level >= ? AND timestamp >= ? AND timestamp <= ? "
        "ORDER BY timestamp DESC LIMIT ?"
    );
    
    query.addBindValue(static_cast<int>(category));
    query.addBindValue(static_cast<int>(minLevel));
    query.addBindValue(startTime.toString(Qt::ISODate));
    query.addBindValue(endTime.toString(Qt::ISODate));
    query.addBindValue(limit);
    
    if (!query.exec()) {
        qWarning() << "查询系统日志失败:" << query.lastError().text();
        return results;
    }
    
    while (query.next()) {
        LogEntry entry;
        entry.logId = query.value(0).toString();
        entry.level = static_cast<LogLevel>(query.value(1).toInt());
        entry.category = static_cast<LogCategory>(query.value(2).toInt());
        entry.message = query.value(3).toString();
        entry.details = query.value(4).toString();
        entry.timestamp = QDateTime::fromString(query.value(5).toString(), Qt::ISODate);
        entry.sourceFile = query.value(6).toString();
        entry.sourceLine = query.value(7).toInt();
        entry.sourceFunction = query.value(8).toString();
        entry.userId = query.value(9).toString();
        entry.sessionId = query.value(10).toString();
        
        results.append(entry);
    }
    
    return results;
}

QList<LogEntry> LogRepository::querySystemLogsByUser(const QString& userId,
                                                     const QDateTime& startTime,
                                                     const QDateTime& endTime,
                                                     int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<LogEntry> results;
    
    if (!m_isInitialized) {
        return results;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "SELECT log_id, level, category, message, details, timestamp, "
        "       source_file, source_line, source_function, user_id, session_id "
        "FROM system_logs "
        "WHERE user_id = ? AND timestamp >= ? AND timestamp <= ? "
        "ORDER BY timestamp DESC LIMIT ?"
    );
    
    query.addBindValue(userId);
    query.addBindValue(startTime.toString(Qt::ISODate));
    query.addBindValue(endTime.toString(Qt::ISODate));
    query.addBindValue(limit);
    
    if (!query.exec()) {
        qWarning() << "查询用户系统日志失败:" << query.lastError().text();
        return results;
    }
    
    while (query.next()) {
        LogEntry entry;
        entry.logId = query.value(0).toString();
        entry.level = static_cast<LogLevel>(query.value(1).toInt());
        entry.category = static_cast<LogCategory>(query.value(2).toInt());
        entry.message = query.value(3).toString();
        entry.details = query.value(4).toString();
        entry.timestamp = QDateTime::fromString(query.value(5).toString(), Qt::ISODate);
        entry.sourceFile = query.value(6).toString();
        entry.sourceLine = query.value(7).toInt();
        entry.sourceFunction = query.value(8).toString();
        entry.userId = query.value(9).toString();
        entry.sessionId = query.value(10).toString();
        
        results.append(entry);
    }
    
    return results;
}

// ==================== 操作日志操作 ====================

bool LogRepository::saveOperationLog(const OperationLog& log)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "INSERT INTO operation_logs ("
        "  log_id, user_id, operation_type, operation_target, operation_result, "
        "  result_message, details, timestamp, ip_address, user_agent, duration_ms"
        ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"
    );
    
    query.addBindValue(log.logId.isEmpty() ? generateUuid() : log.logId);
    query.addBindValue(log.userId);
    query.addBindValue(log.operationType);
    query.addBindValue(log.operationTarget);
    query.addBindValue(log.operationResult);
    query.addBindValue(log.resultMessage);
    query.addBindValue(log.details);
    query.addBindValue(log.timestamp.toString(Qt::ISODate));
    query.addBindValue(log.ipAddress);
    query.addBindValue(log.userAgent);
    query.addBindValue(log.durationMs);
    
    if (!query.exec()) {
        QString error = query.lastError().text();
        qWarning() << "保存操作日志失败:" << error;
        emit logSaveFailed("保存操作日志失败: " + error);
        return false;
    }
    
    return true;
}

QList<OperationLog> LogRepository::queryOperationLogs(const QString& userId,
                                                      const QDateTime& startTime,
                                                      const QDateTime& endTime,
                                                      int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<OperationLog> results;
    
    if (!m_isInitialized) {
        return results;
    }
    
    QSqlQuery query(m_database);
    
    if (userId.isEmpty()) {
        // 查询所有用户的操作日志
        query.prepare(
            "SELECT log_id, user_id, operation_type, operation_target, operation_result, "
            "       result_message, details, timestamp, ip_address, user_agent, duration_ms "
            "FROM operation_logs "
            "WHERE timestamp >= ? AND timestamp <= ? "
            "ORDER BY timestamp DESC LIMIT ?"
        );
        query.addBindValue(startTime.toString(Qt::ISODate));
        query.addBindValue(endTime.toString(Qt::ISODate));
        query.addBindValue(limit);
    } else {
        // 查询指定用户的操作日志
        query.prepare(
            "SELECT log_id, user_id, operation_type, operation_target, operation_result, "
            "       result_message, details, timestamp, ip_address, user_agent, duration_ms "
            "FROM operation_logs "
            "WHERE user_id = ? AND timestamp >= ? AND timestamp <= ? "
            "ORDER BY timestamp DESC LIMIT ?"
        );
        query.addBindValue(userId);
        query.addBindValue(startTime.toString(Qt::ISODate));
        query.addBindValue(endTime.toString(Qt::ISODate));
        query.addBindValue(limit);
    }
    
    if (!query.exec()) {
        qWarning() << "查询操作日志失败:" << query.lastError().text();
        return results;
    }
    
    while (query.next()) {
        OperationLog log;
        log.logId = query.value(0).toString();
        log.userId = query.value(1).toString();
        log.operationType = query.value(2).toString();
        log.operationTarget = query.value(3).toString();
        log.operationResult = query.value(4).toString();
        log.resultMessage = query.value(5).toString();
        log.details = query.value(6).toString();
        log.timestamp = QDateTime::fromString(query.value(7).toString(), Qt::ISODate);
        log.ipAddress = query.value(8).toString();
        log.userAgent = query.value(9).toString();
        log.durationMs = query.value(10).toInt();
        
        results.append(log);
    }
    
    return results;
}

QList<OperationLog> LogRepository::queryOperationLogsByType(const QString& operationType,
                                                            const QDateTime& startTime,
                                                            const QDateTime& endTime,
                                                            int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<OperationLog> results;
    
    if (!m_isInitialized) {
        return results;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "SELECT log_id, user_id, operation_type, operation_target, operation_result, "
        "       result_message, details, timestamp, ip_address, user_agent, duration_ms "
        "FROM operation_logs "
        "WHERE operation_type = ? AND timestamp >= ? AND timestamp <= ? "
        "ORDER BY timestamp DESC LIMIT ?"
    );
    
    query.addBindValue(operationType);
    query.addBindValue(startTime.toString(Qt::ISODate));
    query.addBindValue(endTime.toString(Qt::ISODate));
    query.addBindValue(limit);
    
    if (!query.exec()) {
        qWarning() << "按类型查询操作日志失败:" << query.lastError().text();
        return results;
    }
    
    while (query.next()) {
        OperationLog log;
        log.logId = query.value(0).toString();
        log.userId = query.value(1).toString();
        log.operationType = query.value(2).toString();
        log.operationTarget = query.value(3).toString();
        log.operationResult = query.value(4).toString();
        log.resultMessage = query.value(5).toString();
        log.details = query.value(6).toString();
        log.timestamp = QDateTime::fromString(query.value(7).toString(), Qt::ISODate);
        log.ipAddress = query.value(8).toString();
        log.userAgent = query.value(9).toString();
        log.durationMs = query.value(10).toInt();
        
        results.append(log);
    }
    
    return results;
}

// ==================== 安全日志操作 ====================

bool LogRepository::saveSecurityLog(const SecurityLog& log)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "INSERT INTO security_logs ("
        "  log_id, event_type, severity, user_id, target_user_id, "
        "  ip_address, user_agent, details, timestamp, resolved"
        ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"
    );
    
    query.addBindValue(log.logId.isEmpty() ? generateUuid() : log.logId);
    query.addBindValue(log.eventType);
    query.addBindValue(static_cast<int>(log.severity));
    query.addBindValue(log.userId);
    query.addBindValue(log.targetUserId);
    query.addBindValue(log.ipAddress);
    query.addBindValue(log.userAgent);
    query.addBindValue(log.details);
    query.addBindValue(log.timestamp.toString(Qt::ISODate));
    query.addBindValue(log.resolved ? 1 : 0);
    
    if (!query.exec()) {
        QString error = query.lastError().text();
        qWarning() << "保存安全日志失败:" << error;
        emit logSaveFailed("保存安全日志失败: " + error);
        return false;
    }
    
    return true;
}

QList<SecurityLog> LogRepository::querySecurityLogs(const QString& eventType,
                                                    const QDateTime& startTime,
                                                    const QDateTime& endTime,
                                                    int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<SecurityLog> results;
    
    if (!m_isInitialized) {
        return results;
    }
    
    QSqlQuery query(m_database);
    
    if (eventType.isEmpty()) {
        query.prepare(
            "SELECT log_id, event_type, severity, user_id, target_user_id, "
            "       ip_address, user_agent, details, timestamp, resolved, "
            "       resolved_by, resolved_at, resolution_note "
            "FROM security_logs "
            "WHERE timestamp >= ? AND timestamp <= ? "
            "ORDER BY timestamp DESC LIMIT ?"
        );
        query.addBindValue(startTime.toString(Qt::ISODate));
        query.addBindValue(endTime.toString(Qt::ISODate));
        query.addBindValue(limit);
    } else {
        query.prepare(
            "SELECT log_id, event_type, severity, user_id, target_user_id, "
            "       ip_address, user_agent, details, timestamp, resolved, "
            "       resolved_by, resolved_at, resolution_note "
            "FROM security_logs "
            "WHERE event_type = ? AND timestamp >= ? AND timestamp <= ? "
            "ORDER BY timestamp DESC LIMIT ?"
        );
        query.addBindValue(eventType);
        query.addBindValue(startTime.toString(Qt::ISODate));
        query.addBindValue(endTime.toString(Qt::ISODate));
        query.addBindValue(limit);
    }
    
    if (!query.exec()) {
        qWarning() << "查询安全日志失败:" << query.lastError().text();
        return results;
    }
    
    while (query.next()) {
        SecurityLog log;
        log.logId = query.value(0).toString();
        log.eventType = query.value(1).toString();
        log.severity = static_cast<LogLevel>(query.value(2).toInt());
        log.userId = query.value(3).toString();
        log.targetUserId = query.value(4).toString();
        log.ipAddress = query.value(5).toString();
        log.userAgent = query.value(6).toString();
        log.details = query.value(7).toString();
        log.timestamp = QDateTime::fromString(query.value(8).toString(), Qt::ISODate);
        log.resolved = query.value(9).toInt() == 1;
        log.resolvedBy = query.value(10).toString();
        if (!query.value(11).isNull()) {
            log.resolvedAt = QDateTime::fromString(query.value(11).toString(), Qt::ISODate);
        }
        log.resolutionNote = query.value(12).toString();
        
        results.append(log);
    }
    
    return results;
}

QList<SecurityLog> LogRepository::queryUnresolvedSecurityLogs(int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<SecurityLog> results;
    
    if (!m_isInitialized) {
        return results;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "SELECT log_id, event_type, severity, user_id, target_user_id, "
        "       ip_address, user_agent, details, timestamp, resolved, "
        "       resolved_by, resolved_at, resolution_note "
        "FROM security_logs "
        "WHERE resolved = 0 "
        "ORDER BY severity DESC, timestamp DESC LIMIT ?"
    );
    query.addBindValue(limit);
    
    if (!query.exec()) {
        qWarning() << "查询未处理安全日志失败:" << query.lastError().text();
        return results;
    }
    
    while (query.next()) {
        SecurityLog log;
        log.logId = query.value(0).toString();
        log.eventType = query.value(1).toString();
        log.severity = static_cast<LogLevel>(query.value(2).toInt());
        log.userId = query.value(3).toString();
        log.targetUserId = query.value(4).toString();
        log.ipAddress = query.value(5).toString();
        log.userAgent = query.value(6).toString();
        log.details = query.value(7).toString();
        log.timestamp = QDateTime::fromString(query.value(8).toString(), Qt::ISODate);
        log.resolved = false;
        
        results.append(log);
    }
    
    return results;
}

bool LogRepository::markSecurityLogResolved(const QString& logId,
                                            const QString& resolvedBy,
                                            const QString& resolutionNote)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "UPDATE security_logs "
        "SET resolved = 1, resolved_by = ?, resolved_at = ?, resolution_note = ? "
        "WHERE log_id = ?"
    );
    
    query.addBindValue(resolvedBy);
    query.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    query.addBindValue(resolutionNote);
    query.addBindValue(logId);
    
    if (!query.exec()) {
        qWarning() << "标记安全日志已处理失败:" << query.lastError().text();
        return false;
    }
    
    return query.numRowsAffected() > 0;
}

// ==================== 设备日志操作 ====================

bool LogRepository::saveDeviceLog(const DeviceLog& log)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "INSERT INTO device_logs ("
        "  log_id, device_id, device_type, event_type, level, "
        "  message, details, timestamp, user_id"
        ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)"
    );
    
    query.addBindValue(log.logId.isEmpty() ? generateUuid() : log.logId);
    query.addBindValue(log.deviceId);
    query.addBindValue(log.deviceType);
    query.addBindValue(log.eventType);
    query.addBindValue(static_cast<int>(log.level));
    query.addBindValue(log.message);
    query.addBindValue(log.details);
    query.addBindValue(log.timestamp.toString(Qt::ISODate));
    query.addBindValue(log.userId);
    
    if (!query.exec()) {
        QString error = query.lastError().text();
        qWarning() << "保存设备日志失败:" << error;
        emit logSaveFailed("保存设备日志失败: " + error);
        return false;
    }
    
    return true;
}

QList<DeviceLog> LogRepository::queryDeviceLogs(const QString& deviceId,
                                                const QDateTime& startTime,
                                                const QDateTime& endTime,
                                                int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<DeviceLog> results;
    
    if (!m_isInitialized) {
        return results;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "SELECT log_id, device_id, device_type, event_type, level, "
        "       message, details, timestamp, user_id "
        "FROM device_logs "
        "WHERE device_id = ? AND timestamp >= ? AND timestamp <= ? "
        "ORDER BY timestamp DESC LIMIT ?"
    );
    
    query.addBindValue(deviceId);
    query.addBindValue(startTime.toString(Qt::ISODate));
    query.addBindValue(endTime.toString(Qt::ISODate));
    query.addBindValue(limit);
    
    if (!query.exec()) {
        qWarning() << "查询设备日志失败:" << query.lastError().text();
        return results;
    }
    
    while (query.next()) {
        DeviceLog log;
        log.logId = query.value(0).toString();
        log.deviceId = query.value(1).toString();
        log.deviceType = query.value(2).toString();
        log.eventType = query.value(3).toString();
        log.level = static_cast<LogLevel>(query.value(4).toInt());
        log.message = query.value(5).toString();
        log.details = query.value(6).toString();
        log.timestamp = QDateTime::fromString(query.value(7).toString(), Qt::ISODate);
        log.userId = query.value(8).toString();
        
        results.append(log);
    }
    
    return results;
}

QList<DeviceLog> LogRepository::queryDeviceLogsByType(const QString& deviceType,
                                                      const QDateTime& startTime,
                                                      const QDateTime& endTime,
                                                      int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<DeviceLog> results;
    
    if (!m_isInitialized) {
        return results;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "SELECT log_id, device_id, device_type, event_type, level, "
        "       message, details, timestamp, user_id "
        "FROM device_logs "
        "WHERE device_type = ? AND timestamp >= ? AND timestamp <= ? "
        "ORDER BY timestamp DESC LIMIT ?"
    );
    
    query.addBindValue(deviceType);
    query.addBindValue(startTime.toString(Qt::ISODate));
    query.addBindValue(endTime.toString(Qt::ISODate));
    query.addBindValue(limit);
    
    if (!query.exec()) {
        qWarning() << "按类型查询设备日志失败:" << query.lastError().text();
        return results;
    }
    
    while (query.next()) {
        DeviceLog log;
        log.logId = query.value(0).toString();
        log.deviceId = query.value(1).toString();
        log.deviceType = query.value(2).toString();
        log.eventType = query.value(3).toString();
        log.level = static_cast<LogLevel>(query.value(4).toInt());
        log.message = query.value(5).toString();
        log.details = query.value(6).toString();
        log.timestamp = QDateTime::fromString(query.value(7).toString(), Qt::ISODate);
        log.userId = query.value(8).toString();
        
        results.append(log);
    }
    
    return results;
}

// ==================== 网络日志操作 ====================

bool LogRepository::saveNetworkLog(const NetworkLog& log)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "INSERT INTO network_logs ("
        "  log_id, connection_id, connection_type, event_type, level, "
        "  message, details, timestamp, bytes_sent, bytes_received, duration_ms"
        ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"
    );
    
    query.addBindValue(log.logId.isEmpty() ? generateUuid() : log.logId);
    query.addBindValue(log.connectionId);
    query.addBindValue(log.connectionType);
    query.addBindValue(log.eventType);
    query.addBindValue(static_cast<int>(log.level));
    query.addBindValue(log.message);
    query.addBindValue(log.details);
    query.addBindValue(log.timestamp.toString(Qt::ISODate));
    query.addBindValue(log.bytesSent);
    query.addBindValue(log.bytesReceived);
    query.addBindValue(log.durationMs);
    
    if (!query.exec()) {
        QString error = query.lastError().text();
        qWarning() << "保存网络日志失败:" << error;
        emit logSaveFailed("保存网络日志失败: " + error);
        return false;
    }
    
    return true;
}

QList<NetworkLog> LogRepository::queryNetworkLogs(const QString& connectionType,
                                                  const QDateTime& startTime,
                                                  const QDateTime& endTime,
                                                  int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<NetworkLog> results;
    
    if (!m_isInitialized) {
        return results;
    }
    
    QSqlQuery query(m_database);
    
    if (connectionType.isEmpty()) {
        query.prepare(
            "SELECT log_id, connection_id, connection_type, event_type, level, "
            "       message, details, timestamp, bytes_sent, bytes_received, duration_ms "
            "FROM network_logs "
            "WHERE timestamp >= ? AND timestamp <= ? "
            "ORDER BY timestamp DESC LIMIT ?"
        );
        query.addBindValue(startTime.toString(Qt::ISODate));
        query.addBindValue(endTime.toString(Qt::ISODate));
        query.addBindValue(limit);
    } else {
        query.prepare(
            "SELECT log_id, connection_id, connection_type, event_type, level, "
            "       message, details, timestamp, bytes_sent, bytes_received, duration_ms "
            "FROM network_logs "
            "WHERE connection_type = ? AND timestamp >= ? AND timestamp <= ? "
            "ORDER BY timestamp DESC LIMIT ?"
        );
        query.addBindValue(connectionType);
        query.addBindValue(startTime.toString(Qt::ISODate));
        query.addBindValue(endTime.toString(Qt::ISODate));
        query.addBindValue(limit);
    }
    
    if (!query.exec()) {
        qWarning() << "查询网络日志失败:" << query.lastError().text();
        return results;
    }
    
    while (query.next()) {
        NetworkLog log;
        log.logId = query.value(0).toString();
        log.connectionId = query.value(1).toString();
        log.connectionType = query.value(2).toString();
        log.eventType = query.value(3).toString();
        log.level = static_cast<LogLevel>(query.value(4).toInt());
        log.message = query.value(5).toString();
        log.details = query.value(6).toString();
        log.timestamp = QDateTime::fromString(query.value(7).toString(), Qt::ISODate);
        log.bytesSent = query.value(8).toLongLong();
        log.bytesReceived = query.value(9).toLongLong();
        log.durationMs = query.value(10).toInt();
        
        results.append(log);
    }
    
    return results;
}

// ==================== 性能日志操作 ====================

bool LogRepository::savePerformanceLog(const PerformanceLog& log)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "INSERT INTO performance_logs ("
        "  log_id, metric_type, metric_name, metric_value, metric_unit, "
        "  level, message, details, timestamp"
        ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)"
    );
    
    query.addBindValue(log.logId.isEmpty() ? generateUuid() : log.logId);
    query.addBindValue(log.metricType);
    query.addBindValue(log.metricName);
    query.addBindValue(log.metricValue);
    query.addBindValue(log.metricUnit);
    query.addBindValue(static_cast<int>(log.level));
    query.addBindValue(log.message);
    query.addBindValue(log.details);
    query.addBindValue(log.timestamp.toString(Qt::ISODate));
    
    if (!query.exec()) {
        QString error = query.lastError().text();
        qWarning() << "保存性能日志失败:" << error;
        emit logSaveFailed("保存性能日志失败: " + error);
        return false;
    }
    
    return true;
}

QList<PerformanceLog> LogRepository::queryPerformanceLogs(const QString& metricType,
                                                          const QDateTime& startTime,
                                                          const QDateTime& endTime,
                                                          int limit)
{
    QMutexLocker locker(&m_mutex);
    QList<PerformanceLog> results;
    
    if (!m_isInitialized) {
        return results;
    }
    
    QSqlQuery query(m_database);
    query.prepare(
        "SELECT log_id, metric_type, metric_name, metric_value, metric_unit, "
        "       level, message, details, timestamp "
        "FROM performance_logs "
        "WHERE metric_type = ? AND timestamp >= ? AND timestamp <= ? "
        "ORDER BY timestamp DESC LIMIT ?"
    );
    
    query.addBindValue(metricType);
    query.addBindValue(startTime.toString(Qt::ISODate));
    query.addBindValue(endTime.toString(Qt::ISODate));
    query.addBindValue(limit);
    
    if (!query.exec()) {
        qWarning() << "查询性能日志失败:" << query.lastError().text();
        return results;
    }
    
    while (query.next()) {
        PerformanceLog log;
        log.logId = query.value(0).toString();
        log.metricType = query.value(1).toString();
        log.metricName = query.value(2).toString();
        log.metricValue = query.value(3).toDouble();
        log.metricUnit = query.value(4).toString();
        log.level = static_cast<LogLevel>(query.value(5).toInt());
        log.message = query.value(6).toString();
        log.details = query.value(7).toString();
        log.timestamp = QDateTime::fromString(query.value(8).toString(), Qt::ISODate);
        
        results.append(log);
    }
    
    return results;
}

// ==================== 统计和维护 ====================

LogStatistics LogRepository::getLogStatistics(const QString& logType,
                                             const QDateTime& startTime,
                                             const QDateTime& endTime)
{
    QMutexLocker locker(&m_mutex);
    LogStatistics stats;
    stats.startTime = startTime;
    stats.endTime = endTime;
    
    if (!m_isInitialized) {
        return stats;
    }
    
    QString tableName;
    QString levelColumn = "level";
    
    if (logType == "system") {
        tableName = "system_logs";
    } else if (logType == "operation") {
        tableName = "operation_logs";
        levelColumn = "CASE WHEN operation_result = 'failure' THEN 3 ELSE 2 END";
    } else if (logType == "security") {
        tableName = "security_logs";
        levelColumn = "severity";
    } else if (logType == "device") {
        tableName = "device_logs";
    } else if (logType == "network") {
        tableName = "network_logs";
    } else if (logType == "performance") {
        tableName = "performance_logs";
    } else {
        return stats;
    }
    
    QSqlQuery query(m_database);
    QString sql = QString(
        "SELECT "
        "  COUNT(*) as total, "
        "  SUM(CASE WHEN %1 >= 3 THEN 1 ELSE 0 END) as warning_count, "
        "  SUM(CASE WHEN %1 >= 4 THEN 1 ELSE 0 END) as critical_count "
        "FROM %2 "
        "WHERE timestamp >= ? AND timestamp <= ?"
    ).arg(levelColumn, tableName);
    
    query.prepare(sql);
    query.addBindValue(startTime.toString(Qt::ISODate));
    query.addBindValue(endTime.toString(Qt::ISODate));
    
    if (query.exec() && query.next()) {
        stats.totalCount = query.value(0).toInt();
        stats.warningCount = query.value(1).toInt();
        stats.criticalCount = query.value(2).toInt();
    } else {
        qWarning() << "查询日志统计失败:" << query.lastError().text();
    }
    
    return stats;
}

int LogRepository::cleanupOldLogs(const QString& logType, const QDateTime& beforeDate)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return 0;
    }
    
    QString tableName;
    if (logType == "system") tableName = "system_logs";
    else if (logType == "operation") tableName = "operation_logs";
    else if (logType == "security") tableName = "security_logs";
    else if (logType == "device") tableName = "device_logs";
    else if (logType == "network") tableName = "network_logs";
    else if (logType == "performance") tableName = "performance_logs";
    else return 0;
    
    QSqlQuery query(m_database);
    QString sql = QString("DELETE FROM %1 WHERE timestamp < ?").arg(tableName);
    query.prepare(sql);
    query.addBindValue(beforeDate.toString(Qt::ISODate));
    
    if (!query.exec()) {
        qWarning() << "清理旧日志失败:" << query.lastError().text();
        return 0;
    }
    
    int deletedCount = query.numRowsAffected();
    qInfo() << "清理" << tableName << "旧日志，删除" << deletedCount << "条记录";
    
    return deletedCount;
}

qint64 LogRepository::getDatabaseSize() const
{
    QFileInfo fileInfo(m_dbPath);
    return fileInfo.size();
}

bool LogRepository::isConnected() const
{
    return m_isInitialized && m_database.isOpen();
}

} // namespace RCS

