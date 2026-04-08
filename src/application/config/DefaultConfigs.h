#pragma once

#include <QString>

namespace RCS {

/**
 * @brief 配置版本常量
 */
constexpr const char* CONFIG_VERSION = "2.0.0";

/**
 * @brief 默认配置常量
 */
namespace DefaultConfigs {

    // 应用程序基本信息
    constexpr const char* APP_NAME = "RemoteControlSystem_V2";
    constexpr const char* APP_VERSION = "2.0.0";
    constexpr const char* APP_ORGANIZATION = "RCS";
    constexpr const char* APP_DOMAIN = "rcs.local";
    
    // 窗口默认配置
    constexpr int DEFAULT_WINDOW_WIDTH = 1920;
    constexpr int DEFAULT_WINDOW_HEIGHT = 1080;
    constexpr int DEFAULT_WINDOW_X = 100;
    constexpr int DEFAULT_WINDOW_Y = 100;
    constexpr const char* DEFAULT_WINDOW_TITLE = "远程控制系统 V2";
    
    // 性能默认配置
    constexpr int DEFAULT_MAX_THREADS = 8;
    constexpr int DEFAULT_RENDER_FPS = 60;
    constexpr int DEFAULT_NETWORK_TIMEOUT = 5000;
    constexpr int DEFAULT_CACHE_SIZE = 100;
    
    // 安全默认配置
    constexpr int DEFAULT_SESSION_TIMEOUT = 3600;
    constexpr int DEFAULT_MAX_LOGIN_ATTEMPTS = 3;
    constexpr const char* DEFAULT_ENCRYPTION_ALGORITHM = "AES256";
    
    // 日志默认配置
    constexpr const char* DEFAULT_LOG_PATTERN = "[%{time yyyy-MM-dd hh:mm:ss.zzz}] [%{type}] [%{category}] %{message}";
    constexpr const char* DEFAULT_LOG_FILE_PATH = "./logs/app.log";
    constexpr int DEFAULT_LOG_MAX_FILE_SIZE = 10; // MB
    constexpr int DEFAULT_LOG_MAX_FILES = 5;
    
    // 网络默认配置
    constexpr const char* DEFAULT_SERVER_HOST = "localhost";
    constexpr int DEFAULT_SERVER_PORT = 8080;
    constexpr int DEFAULT_HEARTBEAT_INTERVAL = 30000; // ms
    constexpr int DEFAULT_RECONNECT_INTERVAL = 5000;  // ms
    constexpr int DEFAULT_MAX_RECONNECT_ATTEMPTS = 10;
    
    // 串口默认配置
    constexpr const char* DEFAULT_SERIAL_PORT = "COM1";
    constexpr int DEFAULT_BAUD_RATE = 115200;
    constexpr int DEFAULT_DATA_BITS = 8;
    constexpr int DEFAULT_STOP_BITS = 1;
    constexpr const char* DEFAULT_PARITY = "None";
    
    // 相机默认配置
    constexpr int DEFAULT_CAMERA_WIDTH = 1920;
    constexpr int DEFAULT_CAMERA_HEIGHT = 1080;
    constexpr int DEFAULT_CAMERA_FPS = 30;
    constexpr const char* DEFAULT_CAMERA_FORMAT = "MJPEG";
    
    // 3D显示默认配置
    constexpr int DEFAULT_3D_RENDER_DISTANCE = 1000;
    constexpr float DEFAULT_3D_FOV = 45.0f;
    constexpr float DEFAULT_3D_NEAR_PLANE = 0.1f;
    constexpr float DEFAULT_3D_FAR_PLANE = 1000.0f;
    
    // 手柄默认配置
    constexpr float DEFAULT_JOYSTICK_DEADZONE = 0.05f;
    constexpr float DEFAULT_JOYSTICK_SENSITIVITY = 1.0f;
    constexpr int DEFAULT_JOYSTICK_UPDATE_INTERVAL = 16; // ms (60 FPS)
    
    // 电机默认配置
    constexpr float DEFAULT_MOTOR_MAX_SPEED = 100.0f;
    constexpr float DEFAULT_MOTOR_ACCELERATION = 50.0f;
    constexpr float DEFAULT_MOTOR_DECELERATION = 50.0f;
    constexpr int DEFAULT_MOTOR_UPDATE_INTERVAL = 20; // ms (50 Hz)
    
    // 油缸默认配置
    constexpr float DEFAULT_CYLINDER_MAX_PRESSURE = 10.0f; // MPa
    constexpr float DEFAULT_CYLINDER_MIN_PRESSURE = 0.5f;  // MPa
    constexpr int DEFAULT_CYLINDER_UPDATE_INTERVAL = 100;  // ms (10 Hz)
    
    // 数据库默认配置
    constexpr const char* DEFAULT_DB_TYPE = "SQLite";
    constexpr const char* DEFAULT_DB_NAME = "rcs_data.db";
    constexpr const char* DEFAULT_DB_HOST = "localhost";
    constexpr int DEFAULT_DB_PORT = 5432;
    constexpr int DEFAULT_DB_CONNECTION_TIMEOUT = 30000; // ms
    constexpr int DEFAULT_DB_MAX_CONNECTIONS = 10;
    
    // 文件系统默认配置
    constexpr const char* DEFAULT_DATA_DIR = "./data";
    constexpr const char* DEFAULT_LOG_DIR = "./logs";
    constexpr const char* DEFAULT_CONFIG_DIR = "./config";
    constexpr const char* DEFAULT_TEMP_DIR = "./temp";
    constexpr const char* DEFAULT_BACKUP_DIR = "./backup";
    
    // 主题默认配置
    constexpr const char* DEFAULT_THEME_NAME = "Light";
    constexpr const char* DEFAULT_FONT_FAMILY = "Microsoft YaHei";
    constexpr int DEFAULT_FONT_SIZE = 12;
    constexpr const char* DEFAULT_PRIMARY_COLOR = "#2196F3";
    constexpr const char* DEFAULT_ACCENT_COLOR = "#FF9800";
    
    // 语言默认配置
    constexpr const char* DEFAULT_LANGUAGE = "zh_CN";
    constexpr const char* DEFAULT_LOCALE = "zh_CN";
    
    // 调试默认配置
    constexpr bool DEFAULT_DEBUG_MODE = false;
    constexpr bool DEFAULT_SHOW_FPS = false;
    constexpr bool DEFAULT_SHOW_MEMORY_USAGE = false;
    constexpr bool DEFAULT_VERBOSE_LOGGING = false;
    constexpr bool DEFAULT_PERFORMANCE_MONITOR = false;
    constexpr const char* DEFAULT_DEBUG_OUTPUT_PATH = "./debug";

} // namespace DefaultConfigs

} // namespace RCS
