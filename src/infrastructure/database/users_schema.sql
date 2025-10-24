-- 用户管理系统数据库Schema
-- 数据库文件: users.db
-- 创建时间: 2024-10-24

-- ================================================
-- 用户表
-- ================================================
CREATE TABLE IF NOT EXISTS users (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    user_id TEXT UNIQUE NOT NULL,           -- UUID格式的用户ID
    username TEXT UNIQUE NOT NULL,          -- 用户名(用于登录)
    password_hash TEXT NOT NULL,            -- SHA256密码哈希
    salt TEXT NOT NULL,                     -- 密码盐值
    display_name TEXT,                      -- 显示名称
    email TEXT,                             -- 邮箱
    role INTEGER NOT NULL DEFAULT 0,        -- 角色: 0=Operator, 1=Engineer, 2=Developer
    permissions INTEGER DEFAULT 1,          -- 权限位标志: 1=Read, 2=Write, 4=Execute, 8=Admin
    is_active INTEGER DEFAULT 1,            -- 是否激活: 1=激活, 0=停用
    created_at TEXT NOT NULL,               -- 创建时间(ISO 8601格式)
    last_login_at TEXT,                     -- 最后登录时间
    profile TEXT,                           -- JSON格式的扩展信息
    CONSTRAINT chk_role CHECK (role >= 0 AND role <= 2),
    CONSTRAINT chk_active CHECK (is_active IN (0, 1))
);

-- 用户名索引
CREATE INDEX IF NOT EXISTS idx_users_username ON users(username);
-- 角色索引
CREATE INDEX IF NOT EXISTS idx_users_role ON users(role);
-- 激活状态索引
CREATE INDEX IF NOT EXISTS idx_users_active ON users(is_active);

-- ================================================
-- 用户活动日志表
-- ================================================
CREATE TABLE IF NOT EXISTS user_activities (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    activity_id TEXT UNIQUE NOT NULL,       -- UUID格式的活动ID
    user_id TEXT NOT NULL,                  -- 用户ID
    activity_type TEXT NOT NULL,            -- 活动类型: login, logout, create_user, update_user, delete_user, etc.
    description TEXT,                       -- 活动描述
    details TEXT,                           -- JSON格式的详细信息
    timestamp TEXT NOT NULL,                -- 时间戳(ISO 8601格式)
    ip_address TEXT,                        -- IP地址
    user_agent TEXT,                        -- 用户代理信息
    FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE CASCADE
);

-- 用户ID索引(用于快速查询某个用户的活动)
CREATE INDEX IF NOT EXISTS idx_activities_user_id ON user_activities(user_id);
-- 活动类型索引
CREATE INDEX IF NOT EXISTS idx_activities_type ON user_activities(activity_type);
-- 时间戳索引(用于时间范围查询)
CREATE INDEX IF NOT EXISTS idx_activities_timestamp ON user_activities(timestamp DESC);

-- ================================================
-- 会话表
-- ================================================
CREATE TABLE IF NOT EXISTS sessions (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    session_id TEXT UNIQUE NOT NULL,        -- UUID格式的会话ID
    user_id TEXT NOT NULL,                  -- 用户ID
    token TEXT UNIQUE NOT NULL,             -- 访问令牌(SHA256哈希)
    refresh_token TEXT UNIQUE,              -- 刷新令牌(SHA256哈希)
    created_at TEXT NOT NULL,               -- 创建时间
    expires_at TEXT NOT NULL,               -- 过期时间
    last_activity TEXT NOT NULL,            -- 最后活动时间
    ip_address TEXT,                        -- IP地址
    user_agent TEXT,                        -- 用户代理
    is_valid INTEGER DEFAULT 1,             -- 是否有效: 1=有效, 0=失效
    FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE CASCADE,
    CONSTRAINT chk_valid CHECK (is_valid IN (0, 1))
);

-- Token索引(用于快速验证)
CREATE INDEX IF NOT EXISTS idx_sessions_token ON sessions(token);
-- 用户ID索引(用于查询用户的所有会话)
CREATE INDEX IF NOT EXISTS idx_sessions_user_id ON sessions(user_id);
-- 过期时间索引(用于清理过期会话)
CREATE INDEX IF NOT EXISTS idx_sessions_expires ON sessions(expires_at);
-- 有效性索引
CREATE INDEX IF NOT EXISTS idx_sessions_valid ON sessions(is_valid);

-- ================================================
-- 密码历史表(防止重复使用旧密码)
-- ================================================
CREATE TABLE IF NOT EXISTS password_history (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    user_id TEXT NOT NULL,                  -- 用户ID
    password_hash TEXT NOT NULL,            -- 历史密码哈希
    salt TEXT NOT NULL,                     -- 密码盐值
    changed_at TEXT NOT NULL,               -- 修改时间
    FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE CASCADE
);

-- 用户ID索引
CREATE INDEX IF NOT EXISTS idx_password_history_user_id ON password_history(user_id);

-- ================================================
-- 初始化默认管理员账户
-- ================================================
-- 用户名: admin
-- 密码: admin123 (首次登录后应该修改)
-- 密码哈希 = SHA256(admin123 + salt)
-- 这里使用固定salt "default_salt_2024" 和预计算的哈希值
-- 实际部署时应该由程序生成随机salt

INSERT OR IGNORE INTO users (
    user_id, 
    username, 
    password_hash, 
    salt,
    display_name, 
    email,
    role, 
    permissions,
    is_active,
    created_at,
    profile
) VALUES (
    '00000000-0000-0000-0000-000000000001',
    'admin',
    '8c6976e5b5410415bde908bd4dee15dfb167a9c873fc4bb8a81f6f2ab448a918',  -- admin123
    'default_salt_2024',
    '系统管理员',
    'admin@example.com',
    2,          -- Developer角色
    15,         -- All权限
    1,          -- 激活
    datetime('now'),
    '{"department":"系统部","phone":"","note":"默认管理员账户"}'
);

-- ================================================
-- 统计视图(可选,便于快速查询统计信息)
-- ================================================
CREATE VIEW IF NOT EXISTS v_user_statistics AS
SELECT 
    COUNT(*) as total_users,
    SUM(CASE WHEN is_active = 1 THEN 1 ELSE 0 END) as active_users,
    SUM(CASE WHEN is_active = 0 THEN 1 ELSE 0 END) as inactive_users,
    SUM(CASE WHEN role = 0 THEN 1 ELSE 0 END) as operator_count,
    SUM(CASE WHEN role = 1 THEN 1 ELSE 0 END) as engineer_count,
    SUM(CASE WHEN role = 2 THEN 1 ELSE 0 END) as developer_count
FROM users;

-- ================================================
-- 触发器: 自动记录用户删除活动
-- ================================================
CREATE TRIGGER IF NOT EXISTS trg_user_deleted
AFTER DELETE ON users
FOR EACH ROW
BEGIN
    INSERT INTO user_activities (
        activity_id,
        user_id,
        activity_type,
        description,
        timestamp
    ) VALUES (
        lower(hex(randomblob(16))),
        OLD.user_id,
        'user_deleted',
        'User ' || OLD.username || ' was deleted',
        datetime('now')
    );
END;

-- ================================================
-- 触发器: 自动更新最后登录时间
-- ================================================
-- 注意: 这个触发器在sessions表插入新记录时更新users表
CREATE TRIGGER IF NOT EXISTS trg_update_last_login
AFTER INSERT ON sessions
FOR EACH ROW
BEGIN
    UPDATE users 
    SET last_login_at = datetime('now')
    WHERE user_id = NEW.user_id;
END;

