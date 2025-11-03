#include "LogManager.h"
#include "../config/DefaultConfigs.h"
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QDateTime>
#include <QMutexLocker>
#include <QCoreApplication>
#include <QDebug>
#include <QRegularExpression>

Q_LOGGING_CATEGORY(logManager, "RCS.Log.Manager")

namespace RCS {

// 静态成员定义
LogManager* LogManager::s_instance = nullptr;
QMutex LogManager::s_instanceMutex;

LogManager::LogManager(QObject* parent)
    : QObject(parent)
    , m_formatter(std::make_unique<LogFormatter>())
    , m_flushTimer(new QTimer(this))
{
    qCDebug(logManager) << "创建日志管理器";
    
    // 连接定时器
    connect(m_flushTimer, &QTimer::timeout, this, &LogManager::onFlushTimer);
}

LogManager::~LogManager()
{
    qCDebug(logManager) << "销毁日志管理器";
    shutdown();
}

bool LogManager::initialize(const LogConfig& config)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_isInitialized) {
        qCWarning(logManager) << "日志管理器已经初始化";
        return true;
    }
    
    qCDebug(logManager) << "初始化日志管理器";
    
    m_config = config;
    
    // 设置默认值
    if (m_config.logFilePath.isEmpty()) {
        m_config.logFilePath = getDefaultLogFilePath();
    }
    
    if (m_config.pattern.isEmpty()) {
        m_config.pattern = LogFormatter::getDefaultPattern();
    }
    
    try {
        // 设置格式化器
        m_formatter->setPattern(m_config.pattern);
        
        // 初始化输出目标
        if (m_config.targets & LogTarget::File) {
            if (!initializeLogFile()) {
                qCCritical(logManager) << "初始化日志文件失败";
                return false;
            }
        }
        
        if (m_config.targets & LogTarget::Console) {
            if (!initializeConsoleOutput()) {
                qCWarning(logManager) << "初始化控制台输出失败";
            }
        }
        
        // 设置刷新定时器
        setupFlushTimer();
        
        m_isInitialized = true;
        
        qCDebug(logManager) << "日志管理器初始化完成";
        qCDebug(logManager) << "日志文件路径:" << m_config.logFilePath;
        qCDebug(logManager) << "最小日志级别:" << LogUtils::levelToString(m_config.minLevel);
        qCDebug(logManager) << "输出目标:" << static_cast<int>(m_config.targets);
        
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(logManager) << "日志管理器初始化异常:" << e.what();
        return false;
    } catch (...) {
        qCCritical(logManager) << "日志管理器初始化未知异常";
        return false;
    }
}

void LogManager::shutdown()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return;
    }
    
    qCDebug(logManager) << "关闭日志管理器";
    
    // 停止定时器
    if (m_flushTimer) {
        m_flushTimer->stop();
    }
    
    // 刷新缓冲区
    flush();
    
    // 关闭文件
    if (m_logStream) {
        m_logStream.reset();
    }
    
    if (m_logFile) {
        m_logFile->close();
        m_logFile.reset();
    }
    
    m_isInitialized = false;
    
    qCDebug(logManager) << "日志管理器已关闭";
}

void LogManager::setConfig(const LogConfig& config)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_isInitialized) {
        qCWarning(logManager) << "日志管理器已初始化，需要重新初始化以应用新配置";
        shutdown();
    }
    
    m_config = config;
    
    if (m_isInitialized) {
        initialize(m_config);
    }
}

void LogManager::writeLog(LogLevel level, LogCategory category, const QString& message,
                         const QString& file, int line, const QString& function)
{
    if (!m_enabled || !shouldLog(level)) {
        return;
    }
    
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return;
    }
    
    QDateTime timestamp = QDateTime::currentDateTime();
    
    // 格式化消息
    QString formattedMessage = m_formatter->format(level, category, message, timestamp, file, line, function);
    
    // 输出到各个目标
    if (m_config.targets & LogTarget::Console) {
        writeToConsole(formattedMessage);
    }
    
    if (m_config.targets & LogTarget::File) {
        writeToFile(formattedMessage);
    }
    
    if (m_config.targets & LogTarget::Network) {
        writeToNetwork(formattedMessage);
    }
    
    if (m_config.targets & LogTarget::Database) {
        writeToDatabase(formattedMessage);
    }
    
    // 发送信号
    emit logWritten(level, category, message, timestamp);
    
    // 检查是否需要轮转日志文件
    if ((m_config.targets & LogTarget::File) && m_config.enableRotation && needsRotation()) {
        rotateLogFile();
    }
}

void LogManager::debug(LogCategory category, const QString& message,
                      const QString& file, int line, const QString& function)
{
    writeLog(LogLevel::Debug, category, message, file, line, function);
}

void LogManager::info(LogCategory category, const QString& message,
                     const QString& file, int line, const QString& function)
{
    writeLog(LogLevel::Info, category, message, file, line, function);
}

void LogManager::warning(LogCategory category, const QString& message,
                        const QString& file, int line, const QString& function)
{
    writeLog(LogLevel::Warning, category, message, file, line, function);
}

void LogManager::critical(LogCategory category, const QString& message,
                         const QString& file, int line, const QString& function)
{
    writeLog(LogLevel::Critical, category, message, file, line, function);
}

void LogManager::fatal(LogCategory category, const QString& message,
                      const QString& file, int line, const QString& function)
{
    writeLog(LogLevel::Fatal, category, message, file, line, function);
}

void LogManager::setFormatter(std::unique_ptr<LogFormatter> formatter)
{
    QMutexLocker locker(&m_mutex);
    
    if (formatter) {
        m_formatter = std::move(formatter);
        qCDebug(logManager) << "日志格式化器已更新";
    }
}

void LogManager::flush()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_logStream) {
        m_logStream->flush();
    }
    
    if (m_logFile) {
        m_logFile->flush();
    }
}

bool LogManager::rotateLogFile()
{
    if (!m_logFile || !m_logStream) {
        return false;
    }
    
    qCDebug(logManager) << "开始轮转日志文件";
    
    QString oldFilePath = m_config.logFilePath;
    QString newFilePath = generateRotatedFileName();
    
    // 关闭当前文件
    m_logStream.reset();
    m_logFile->close();
    
    // 重命名当前文件
    if (!QFile::rename(oldFilePath, newFilePath)) {
        qCWarning(logManager) << "重命名日志文件失败:" << oldFilePath << "->" << newFilePath;
        
        // 重新打开原文件
        if (!m_logFile->open(QIODevice::WriteOnly | QIODevice::Append)) {
            qCCritical(logManager) << "重新打开日志文件失败:" << m_logFile->errorString();
            return false;
        }
        m_logStream = std::make_unique<QTextStream>(m_logFile.get());
        return false;
    }
    
    // 创建新的日志文件
    if (!m_logFile->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qCCritical(logManager) << "创建新日志文件失败:" << m_logFile->errorString();
        return false;
    }
    
    m_logStream = std::make_unique<QTextStream>(m_logFile.get());
    
    // 清理旧日志文件
    cleanupOldLogs();
    
    qCDebug(logManager) << "日志文件轮转完成:" << oldFilePath << "->" << newFilePath;
    emit logFileRotated(oldFilePath, newFilePath);
    
    return true;
}

void LogManager::cleanupOldLogs()
{
    QStringList logFiles = getLogFiles();
    
    // 按修改时间排序，最新的在前面
    std::sort(logFiles.begin(), logFiles.end(), [](const QString& a, const QString& b) {
        QFileInfo infoA(a);
        QFileInfo infoB(b);
        return infoA.lastModified() > infoB.lastModified();
    });
    
    // 删除超出数量限制的文件
    while (logFiles.size() > m_config.maxFiles) {
        QString fileToRemove = logFiles.takeLast();
        if (QFile::remove(fileToRemove)) {
            qCDebug(logManager) << "删除旧日志文件:" << fileToRemove;
        } else {
            qCWarning(logManager) << "删除旧日志文件失败:" << fileToRemove;
        }
    }
}

qint64 LogManager::getCurrentLogFileSize() const
{
    if (m_logFile) {
        return m_logFile->size();
    }
    return 0;
}

bool LogManager::needsRotation() const
{
    if (!m_config.enableRotation) {
        return false;
    }
    
    qint64 currentSize = getCurrentLogFileSize();
    qint64 maxSize = static_cast<qint64>(m_config.maxFileSize) * 1024 * 1024; // MB转字节
    
    return currentSize >= maxSize;
}

void LogManager::setMinLogLevel(LogLevel level)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_config.minLevel != level) {
        m_config.minLevel = level;
        qCDebug(logManager) << "最小日志级别已更新:" << LogUtils::levelToString(level);
    }
}

void LogManager::setEnabled(bool enabled)
{
    if (m_enabled != enabled) {
        m_enabled = enabled;
        qCDebug(logManager) << "日志输出" << (enabled ? "启用" : "禁用");
    }
}

LogManager* LogManager::instance()
{
    QMutexLocker locker(&s_instanceMutex);
    
    if (!s_instance) {
        s_instance = new LogManager();
    }
    
    return s_instance;
}

void LogManager::onFlushTimer()
{
    flush();
}

bool LogManager::initializeLogFile()
{
    ensureLogDirectory();
    
    m_logFile = std::make_unique<QFile>(m_config.logFilePath);
    
    if (!m_logFile->open(QIODevice::WriteOnly | QIODevice::Append)) {
        qCCritical(logManager) << "打开日志文件失败:" << m_logFile->errorString();
        emit logError("打开日志文件失败: " + m_logFile->errorString());
        return false;
    }
    
    m_logStream = std::make_unique<QTextStream>(m_logFile.get());
    m_logStream->setCodec("UTF-8");
    
    qCDebug(logManager) << "日志文件初始化完成:" << m_config.logFilePath;
    return true;
}

bool LogManager::initializeConsoleOutput()
{
    // 控制台输出不需要特殊初始化
    qCDebug(logManager) << "控制台输出初始化完成";
    return true;
}

void LogManager::setupFlushTimer()
{
    if (m_config.flushInterval > 0) {
        m_flushTimer->setInterval(m_config.flushInterval);
        m_flushTimer->start();
        qCDebug(logManager) << "刷新定时器已启动，间隔:" << m_config.flushInterval << "ms";
    }
}

void LogManager::writeToConsole(const QString& formattedMessage)
{
    // 输出到标准输出
    QTextStream(stdout) << formattedMessage << Qt::endl;
}

void LogManager::writeToFile(const QString& formattedMessage)
{
    if (m_logStream) {
        *m_logStream << formattedMessage << Qt::endl;
        
        if (!m_config.enableAsync) {
            m_logStream->flush();
        }
    }
}

void LogManager::writeToNetwork(const QString& formattedMessage)
{
    // 网络日志功能未启用
    // 如需网络日志，请使用远程日志服务器（如Syslog, ELK等）
    Q_UNUSED(formattedMessage)
}

void LogManager::writeToDatabase(const QString& formattedMessage)
{
    // LogManager不直接写数据库
    // 数据库日志已由LogService + LogRepository实现
    // 参见: src/services/log/LogService.cpp
    Q_UNUSED(formattedMessage)
}

QString LogManager::generateRotatedFileName() const
{
    QFileInfo fileInfo(m_config.logFilePath);
    QString baseName = fileInfo.completeBaseName();
    QString suffix = fileInfo.suffix();
    QString dir = fileInfo.absolutePath();
    
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
    
    return QDir(dir).filePath(QString("%1_%2.%3").arg(baseName, timestamp, suffix));
}

QStringList LogManager::getLogFiles() const
{
    QFileInfo fileInfo(m_config.logFilePath);
    QString baseName = fileInfo.completeBaseName();
    QString suffix = fileInfo.suffix();
    QDir logDir(fileInfo.absolutePath());
    
    // 匹配模式：baseName_*.suffix
    QString pattern = QString("%1_*.%2").arg(baseName, suffix);
    QStringList nameFilters;
    nameFilters << pattern;
    
    QStringList logFiles = logDir.entryList(nameFilters, QDir::Files, QDir::Time);
    
    // 转换为绝对路径
    for (QString& fileName : logFiles) {
        fileName = logDir.absoluteFilePath(fileName);
    }
    
    return logFiles;
}

bool LogManager::shouldLog(LogLevel level) const
{
    return static_cast<int>(level) >= static_cast<int>(m_config.minLevel);
}

QString LogManager::getDefaultLogFilePath() const
{
    QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(appDataPath).filePath("logs/app.log");
}

void LogManager::ensureLogDirectory()
{
    QFileInfo fileInfo(m_config.logFilePath);
    QDir logDir = fileInfo.dir();
    
    if (!logDir.exists()) {
        if (!logDir.mkpath(".")) {
            qCCritical(logManager) << "无法创建日志目录:" << logDir.absolutePath();
        } else {
            qCDebug(logManager) << "日志目录已创建:" << logDir.absolutePath();
        }
    }
}

} // namespace RCS
