/**
 * @file ErrorManagerSimplifiedTest.cpp
 * @brief 简化版 ErrorManager 测试示例
 */

#include "../../src/application/error/ErrorManager.h"
#include "../../src/application/error/ErrorCode.h"
#include <QCoreApplication>
#include <QDebug>

using namespace RCS;

void testBasicUsage()
{
    qDebug() << "\n=== 测试基本用法 ===";
    
    // 初始化
    auto errorManager = ErrorManager::instance();
    
    ErrorManagerConfig config;
    config.enableErrorLogging = true;
    config.maxErrorHistory = 10;
    
    if (!errorManager->initialize(config)) {
        qCritical() << "初始化失败";
        return;
    }
    
    // 报告错误
    REPORT_ERROR(
        ErrorCodes::COMM_SERIAL_PORT_ERROR,
        "Failed to open serial port /dev/ttyUSB0"
    );
    
    REPORT_ERROR_WITH_CONTEXT(
        ErrorCodes::CAMERA_NOT_CONNECTED,
        "Camera initialization failed",
        "CameraService::openCamera"
    );
    
    QVariantMap data;
    data["motorId"] = 1;
    data["speed"] = 100;
    
    REPORT_ERROR_WITH_DATA(
        ErrorCodes::MOTOR_CONTROL_FAILED,
        "Failed to control motor",
        "MotorService::controlMotor",
        data
    );
}

void testStatistics()
{
    qDebug() << "\n=== 测试错误统计 ===";
    
    auto errorManager = ErrorManager::instance();
    
    // 获取统计
    auto stats = errorManager->getStatistics();
    
    qDebug() << "总错误数:" << stats.totalErrors;
    qDebug() << "通信错误数:" << stats.errorsByCategory[ErrorCategory::Communication];
    qDebug() << "设备错误数:" << stats.errorsByCategory[ErrorCategory::Device];
    qDebug() << "警告数:" << stats.errorsByLevel[ErrorLevel::Warning];
    qDebug() << "错误数:" << stats.errorsByLevel[ErrorLevel::Error];
}

void testHistory()
{
    qDebug() << "\n=== 测试错误历史 ===";
    
    auto errorManager = ErrorManager::instance();
    
    // 获取历史记录
    auto history = errorManager->getErrorHistory(5);
    
    qDebug() << "最近 5 条错误:";
    for (const auto& error : history) {
        qDebug() << "-" << error.errorCode.name() << ":" << error.message;
    }
}

void testSignals()
{
    qDebug() << "\n=== 测试信号 ===";
    
    auto errorManager = ErrorManager::instance();
    
    // 连接信号
    QObject::connect(errorManager, &ErrorManager::errorReported,
        [](const ErrorInfo& errorInfo) {
            qDebug() << "收到错误信号:" << errorInfo.errorCode.name() << "-" << errorInfo.message;
        });
    
    // 报告错误
    REPORT_ERROR(
        ErrorCodes::NETWORK_CONNECTION_FAILED,
        "Network connection failed"
    );
}

void testCleanup()
{
    qDebug() << "\n=== 测试清理 ===";
    
    auto errorManager = ErrorManager::instance();
    
    qDebug() << "清理前错误数:" << errorManager->getStatistics().totalErrors;
    
    // 重置统计
    errorManager->resetStatistics();
    qDebug() << "重置统计后错误数:" << errorManager->getStatistics().totalErrors;
    
    // 清空历史
    errorManager->clearErrorHistory();
    qDebug() << "清空历史后记录数:" << errorManager->getErrorHistory().size();
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    
    qDebug() << "========== 简化版 ErrorManager 测试 ==========";
    
    testBasicUsage();
    testStatistics();
    testHistory();
    testSignals();
    testCleanup();
    
    qDebug() << "\n========== 测试完成 ==========";
    
    return 0;
}

/**
 * 预期输出：
 * 
 * ========== 简化版 ErrorManager 测试 ==========
 * 
 * === 测试基本用法 ===
 * [COMM_SERIAL_PORT_ERROR] 2025-11-26 06:44:42 | Failed to open serial port /dev/ttyUSB0
 * [CAMERA_NOT_CONNECTED] 2025-11-26 06:44:42 | Camera initialization failed | Context: CameraService::openCamera
 * [MOTOR_CONTROL_FAILED] 2025-11-26 06:44:42 | Failed to control motor | Context: MotorService::controlMotor
 * 
 * === 测试错误统计 ===
 * 总错误数: 3
 * 通信错误数: 1
 * 设备错误数: 2
 * 警告数: 1
 * 错误数: 2
 * 
 * === 测试错误历史 ===
 * 最近 5 条错误:
 * - MOTOR_CONTROL_FAILED : Failed to control motor
 * - CAMERA_NOT_CONNECTED : Camera initialization failed
 * - COMM_SERIAL_PORT_ERROR : Failed to open serial port /dev/ttyUSB0
 * 
 * === 测试信号 ===
 * 收到错误信号: NETWORK_CONNECTION_FAILED - Network connection failed
 * [NETWORK_CONNECTION_FAILED] 2025-11-26 06:44:42 | Network connection failed
 * 
 * === 测试清理 ===
 * 清理前错误数: 4
 * 重置统计后错误数: 0
 * 清空历史后记录数: 0
 * 
 * ========== 测试完成 ==========
 */








