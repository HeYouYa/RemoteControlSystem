-- 日志管理系统数据库Schema
-- 数据库文件: logs.db
-- 创建时间: 2025-10-25

-- ================================================
-- 系统日志表
-- ================================================
CREATE TABLE IF NOT EXISTS system_logs (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    log_id TEXT UNIQUE NOT NULL,            -- UUID格式的日志ID
    level INTEGER NOT NULL,                  -- 日志级别: 0=Trace, 1=Debug, 2=Info, 3=Warning, 4=Critical, 5=Fatal
    category INTEGER NOT NULL,               -- 日志分类: 0=System, 1=Application, 2=Network, 3=Device, 4=User, 5=Security, 6=Performance, 7=Debug
    message TEXT NOT NULL,                   -- 日志消息
    details TEXT,                            -- JSON格式详细信息
    timestamp TEXT NOT NULL,                 -- 时间戳(ISO 8601格式)
    source_file TEXT,                        -- 源文件路径
    source_line INTEGER,                     -- 源文件行号
    source_function TEXT,                    -- 源函数名
    user_id TEXT,                            -- 操作用户ID(如果有)
    session_id TEXT,                         -- 会话ID(如果有)
    CONSTRAINT chk_level CHECK (level >= 0 AND level <= 5),
    CONSTRAINT chk_category CHECK (category >= 0 AND category <= 7)
);

-- 时间戳索引(用于时间范围查询)
CREATE INDEX IF NOT EXISTS idx_system_logs_timestamp ON system_logs(timestamp DESC);
-- 日志级别索引
CREATE INDEX IF NOT EXISTS idx_system_logs_level ON system_logs(level);
-- 日志分类索引
CREATE INDEX IF NOT EXISTS idx_system_logs_category ON system_logs(category);
-- 用户ID索引
CREATE INDEX IF NOT EXISTS idx_system_logs_user_id ON system_logs(user_id);
-- 复合索引(分类+时间)
CREATE INDEX IF NOT EXISTS idx_system_logs_category_time ON system_logs(category, timestamp DESC);

-- ================================================
-- 操作日志表
-- ================================================
CREATE TABLE IF NOT EXISTS operation_logs (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    log_id TEXT UNIQUE NOT NULL,            -- UUID格式的日志ID
    user_id TEXT NOT NULL,                  -- 用户ID
    operation_type TEXT NOT NULL,           -- 操作类型: device_control, config_change, file_operation, etc.
    operation_target TEXT,                  -- 操作目标
    operation_result TEXT,                  -- 操作结果: success, failure, partial
    result_message TEXT,                    -- 结果消息
    details TEXT,                           -- JSON格式详细信息
    timestamp TEXT NOT NULL,                -- 时间戳(ISO 8601格式)
    ip_address TEXT,                        -- IP地址
    user_agent TEXT,                        -- 用户代理信息
    duration_ms INTEGER,                    -- 操作耗时(毫秒)
    FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE CASCADE
);

-- 用户ID索引
CREATE INDEX IF NOT EXISTS idx_operation_logs_user_id ON operation_logs(user_id);
-- 操作类型索引
CREATE INDEX IF NOT EXISTS idx_operation_logs_type ON operation_logs(operation_type);
-- 时间戳索引
CREATE INDEX IF NOT EXISTS idx_operation_logs_timestamp ON operation_logs(timestamp DESC);
-- 操作结果索引
CREATE INDEX IF NOT EXISTS idx_operation_logs_result ON operation_logs(operation_result);
-- 复合索引(用户+时间)
CREATE INDEX IF NOT EXISTS idx_operation_logs_user_time ON operation_logs(user_id, timestamp DESC);

-- ================================================
-- 安全日志表
-- ================================================
CREATE TABLE IF NOT EXISTS security_logs (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    log_id TEXT UNIQUE NOT NULL,            -- UUID格式的日志ID
    event_type TEXT NOT NULL,               -- 安全事件类型: auth_attempt, auth_success, auth_failure, permission_denied, etc.
    severity INTEGER NOT NULL,              -- 严重程度: 0=Info, 1=Warning, 2=Error, 3=Critical, 4=Fatal
    user_id TEXT,                           -- 相关用户ID
    target_user_id TEXT,                    -- 目标用户ID(如修改其他用户)
    ip_address TEXT,                        -- IP地址
    user_agent TEXT,                        -- 用户代理信息
    details TEXT,                           -- JSON格式详细信息
    timestamp TEXT NOT NULL,                -- 时间戳(ISO 8601格式)
    resolved INTEGER DEFAULT 0,             -- 是否已处理: 0=未处理, 1=已处理
    resolved_by TEXT,                       -- 处理人ID
    resolved_at TEXT,                       -- 处理时间
    resolution_note TEXT,                   -- 处理说明
    CONSTRAINT chk_severity CHECK (severity >= 0 AND severity <= 4),
    CONSTRAINT chk_resolved CHECK (resolved IN (0, 1))
);

-- 事件类型索引
CREATE INDEX IF NOT EXISTS idx_security_logs_event_type ON security_logs(event_type);
-- 严重程度索引
CREATE INDEX IF NOT EXISTS idx_security_logs_severity ON security_logs(severity);
-- 用户ID索引
CREATE INDEX IF NOT EXISTS idx_security_logs_user_id ON security_logs(user_id);
-- 时间戳索引
CREATE INDEX IF NOT EXISTS idx_security_logs_timestamp ON security_logs(timestamp DESC);
-- 处理状态索引
CREATE INDEX IF NOT EXISTS idx_security_logs_resolved ON security_logs(resolved);
-- 复合索引(事件类型+时间)
CREATE INDEX IF NOT EXISTS idx_security_logs_type_time ON security_logs(event_type, timestamp DESC);

-- ================================================
-- 设备日志表
-- ================================================
CREATE TABLE IF NOT EXISTS device_logs (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    log_id TEXT UNIQUE NOT NULL,            -- UUID格式的日志ID
    device_id TEXT NOT NULL,                -- 设备ID
    device_type TEXT NOT NULL,              -- 设备类型: motor, camera, cylinder, etc.
    event_type TEXT NOT NULL,               -- 事件类型: connect, disconnect, state_change, error, etc.
    level INTEGER NOT NULL,                 -- 日志级别
    message TEXT NOT NULL,                  -- 日志消息
    details TEXT,                           -- JSON格式详细信息
    timestamp TEXT NOT NULL,                -- 时间戳(ISO 8601格式)
    user_id TEXT,                           -- 操作用户ID
    CONSTRAINT chk_level CHECK (level >= 0 AND level <= 5)
);

-- 设备ID索引
CREATE INDEX IF NOT EXISTS idx_device_logs_device_id ON device_logs(device_id);
-- 设备类型索引
CREATE INDEX IF NOT EXISTS idx_device_logs_device_type ON device_logs(device_type);
-- 事件类型索引
CREATE INDEX IF NOT EXISTS idx_device_logs_event_type ON device_logs(event_type);
-- 日志级别索引
CREATE INDEX IF NOT EXISTS idx_device_logs_level ON device_logs(level);
-- 时间戳索引
CREATE INDEX IF NOT EXISTS idx_device_logs_timestamp ON device_logs(timestamp DESC);
-- 复合索引(设备+时间)
CREATE INDEX IF NOT EXISTS idx_device_logs_device_time ON device_logs(device_id, timestamp DESC);

-- ================================================
-- 网络日志表
-- ================================================
CREATE TABLE IF NOT EXISTS network_logs (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    log_id TEXT UNIQUE NOT NULL,            -- UUID格式的日志ID
    connection_id TEXT,                     -- 连接ID
    connection_type TEXT NOT NULL,          -- 连接类型: serial, tcp, udp, websocket
    event_type TEXT NOT NULL,               -- 事件类型: connect, disconnect, send, receive, error
    level INTEGER NOT NULL,                 -- 日志级别
    message TEXT NOT NULL,                  -- 日志消息
    details TEXT,                           -- JSON格式详细信息
    timestamp TEXT NOT NULL,                -- 时间戳(ISO 8601格式)
    bytes_sent INTEGER DEFAULT 0,           -- 发送字节数
    bytes_received INTEGER DEFAULT 0,       -- 接收字节数
    duration_ms INTEGER,                    -- 持续时间(毫秒)
    CONSTRAINT chk_level CHECK (level >= 0 AND level <= 5)
);

-- 连接ID索引
CREATE INDEX IF NOT EXISTS idx_network_logs_connection_id ON network_logs(connection_id);
-- 连接类型索引
CREATE INDEX IF NOT EXISTS idx_network_logs_connection_type ON network_logs(connection_type);
-- 事件类型索引
CREATE INDEX IF NOT EXISTS idx_network_logs_event_type ON network_logs(event_type);
-- 时间戳索引
CREATE INDEX IF NOT EXISTS idx_network_logs_timestamp ON network_logs(timestamp DESC);

-- ================================================
-- 性能日志表
-- ================================================
CREATE TABLE IF NOT EXISTS performance_logs (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    log_id TEXT UNIQUE NOT NULL,            -- UUID格式的日志ID
    metric_type TEXT NOT NULL,              -- 指标类型: cpu, memory, response_time, query_time, etc.
    metric_name TEXT NOT NULL,              -- 指标名称
    metric_value REAL NOT NULL,             -- 指标值
    metric_unit TEXT,                       -- 指标单位: %, ms, MB, etc.
    level INTEGER NOT NULL,                 -- 日志级别
    message TEXT,                           -- 日志消息
    details TEXT,                           -- JSON格式详细信息
    timestamp TEXT NOT NULL,                -- 时间戳(ISO 8601格式)
    CONSTRAINT chk_level CHECK (level >= 0 AND level <= 5)
);

-- 指标类型索引
CREATE INDEX IF NOT EXISTS idx_performance_logs_metric_type ON performance_logs(metric_type);
-- 指标名称索引
CREATE INDEX IF NOT EXISTS idx_performance_logs_metric_name ON performance_logs(metric_name);
-- 时间戳索引
CREATE INDEX IF NOT EXISTS idx_performance_logs_timestamp ON performance_logs(timestamp DESC);
-- 复合索引(指标类型+时间)
CREATE INDEX IF NOT EXISTS idx_performance_logs_type_time ON performance_logs(metric_type, timestamp DESC);

-- ================================================
-- 日志统计视图(可选)
-- ================================================
CREATE VIEW IF NOT EXISTS v_log_statistics AS
SELECT 
    'system' as log_type,
    COUNT(*) as total_count,
    SUM(CASE WHEN level >= 3 THEN 1 ELSE 0 END) as warning_and_above,
    SUM(CASE WHEN level >= 4 THEN 1 ELSE 0 END) as critical_and_above,
    DATE(timestamp) as log_date
FROM system_logs
GROUP BY DATE(timestamp)
UNION ALL
SELECT 
    'operation' as log_type,
    COUNT(*) as total_count,
    SUM(CASE WHEN operation_result = 'failure' THEN 1 ELSE 0 END) as warning_and_above,
    0 as critical_and_above,
    DATE(timestamp) as log_date
FROM operation_logs
GROUP BY DATE(timestamp)
UNION ALL
SELECT 
    'security' as log_type,
    COUNT(*) as total_count,
    SUM(CASE WHEN severity >= 1 THEN 1 ELSE 0 END) as warning_and_above,
    SUM(CASE WHEN severity >= 3 THEN 1 ELSE 0 END) as critical_and_above,
    DATE(timestamp) as log_date
FROM security_logs
GROUP BY DATE(timestamp);

-- ================================================
-- 触发器: 自动清理旧日志(超过90天)
-- ================================================
-- 注意: 这个触发器需要通过应用程序定期触发
-- 这里只是预留结构，实际清理逻辑应该在应用层实现

-- ================================================
-- 初始化说明
-- ================================================
-- 本Schema应该在应用启动时自动创建
-- 日志数据库路径: ~/.local/share/RCS Development Team/RemoteControlSystem_V2/logs.db
-- 建议定期备份日志数据库
-- 建议实施日志轮转策略，避免数据库过大

