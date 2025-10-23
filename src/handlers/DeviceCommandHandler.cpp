#include "DeviceCommandHandler.h"
#include "../commands/DeviceCommands.h"
#include "../services/device/MotorService.h"
#include <QDebug>

namespace RCS {

DeviceCommandHandler::DeviceCommandHandler()
    : m_motorService(nullptr)
{
    qDebug() << "[DeviceCommandHandler] 创建设备命令处理器";
}

DeviceCommandHandler::~DeviceCommandHandler()
{
    qDebug() << "[DeviceCommandHandler] 销毁设备命令处理器";
}

void DeviceCommandHandler::setMotorService(MotorService* motorService)
{
    m_motorService = motorService;
    qDebug() << "[DeviceCommandHandler] 设置电机服务";
}

bool DeviceCommandHandler::handle(std::shared_ptr<ICommand> command)
{
    return handleCommand(command);
}

bool DeviceCommandHandler::canHandle(const QString& commandType) const
{
    return commandType == "MOTOR_CONTROL" ||
           commandType == "MOTOR_STOP" ||
           commandType == "MOTOR_CALIBRATE";
}

bool DeviceCommandHandler::handleCommand(std::shared_ptr<ICommand> command)
{
    if (!command) {
        qWarning() << "[DeviceCommandHandler] 命令为空";
        return false;
    }
    
    QString cmdType = command->getType();
    qDebug() << "[DeviceCommandHandler] 处理设备命令:" << cmdType;
    
    // 根据命令类型分发到对应的处理函数
    if (cmdType == "MOTOR_CONTROL") {
        return handleControlMotor(command);
    }
    else if (cmdType == "MOTOR_STOP") {
        return handleMotorStop(command);
    }
    else if (cmdType == "MOTOR_CALIBRATE") {
        return handleMotorCalibrate(command);
    }
    
    qWarning() << "[DeviceCommandHandler] 未知的设备命令类型:" << cmdType;
    return false;
}

bool DeviceCommandHandler::handleControlMotor(std::shared_ptr<ICommand> command)
{
    if (!m_motorService) {
        qWarning() << "[DeviceCommandHandler] 电机服务未设置";
        return false;
    }
    
    // 转换为具体的命令类型
    auto cmd = std::dynamic_pointer_cast<ControlMotorCommand>(command);
    if (!cmd) {
        qWarning() << "[DeviceCommandHandler] 命令类型转换失败: ControlMotorCommand";
        return false;
    }
    
    qDebug() << "[DeviceCommandHandler] 控制电机:"
             << "ID=" << cmd->motorId()
             << "类型=" << static_cast<int>(cmd->controlType())
             << "值=" << cmd->value();
    
    // 调用电机服务执行控制
    bool success = m_motorService->controlMotor(
        cmd->motorId(),
        cmd->controlType(),
        cmd->value()
    );
    
    if (success) {
        qDebug() << "[DeviceCommandHandler] 电机控制命令执行成功";
    } else {
        qWarning() << "[DeviceCommandHandler] 电机控制命令执行失败";
    }
    
    return success;
}

bool DeviceCommandHandler::handleMotorStop(std::shared_ptr<ICommand> command)
{
    if (!m_motorService) {
        qWarning() << "[DeviceCommandHandler] 电机服务未设置";
        return false;
    }
    
    auto cmd = std::dynamic_pointer_cast<MotorStopCommand>(command);
    if (!cmd) {
        qWarning() << "[DeviceCommandHandler] 命令类型转换失败: MotorStopCommand";
        return false;
    }
    
    qDebug() << "[DeviceCommandHandler] 停止电机:" << cmd->motorId();
    
    bool success = m_motorService->stopMotor(cmd->motorId());
    
    if (success) {
        qDebug() << "[DeviceCommandHandler] 电机停止命令执行成功";
    } else {
        qWarning() << "[DeviceCommandHandler] 电机停止命令执行失败";
    }
    
    return success;
}

bool DeviceCommandHandler::handleMotorCalibrate(std::shared_ptr<ICommand> command)
{
    if (!m_motorService) {
        qWarning() << "[DeviceCommandHandler] 电机服务未设置";
        return false;
    }
    
    auto cmd = std::dynamic_pointer_cast<MotorCalibrateCommand>(command);
    if (!cmd) {
        qWarning() << "[DeviceCommandHandler] 命令类型转换失败: MotorCalibrateCommand";
        return false;
    }
    
    qDebug() << "[DeviceCommandHandler] 校准电机:" << cmd->motorId();
    
    bool success = m_motorService->calibrateMotor(cmd->motorId());
    
    if (success) {
        qDebug() << "[DeviceCommandHandler] 电机校准命令执行成功";
    } else {
        qWarning() << "[DeviceCommandHandler] 电机校准命令执行失败";
    }
    
    return success;
}

} // namespace RCS

