#ifndef RCS_DEVICE_COMMAND_HANDLER_H
#define RCS_DEVICE_COMMAND_HANDLER_H

#include "../common/interfaces/ICommand.h"
#include <QObject>
#include <memory>

namespace RCS {

// 前向声明
class MotorService;
class CylinderService;

/**
 * @brief 设备命令处理器
 * 
 * 负责处理所有设备相关的命令（电机、油缸、相机等）
 * 将命令分发到相应的设备服务
 */
class DeviceCommandHandler : public ICommandHandler
{
public:
    explicit DeviceCommandHandler();
    ~DeviceCommandHandler() override;
    
    /**
     * @brief 设置电机服务
     */
    void setMotorService(MotorService* motorService);
    
    /**
     * @brief 设置油缸服务
     */
    void setCylinderService(CylinderService* cylinderService);
    
    // ICommandHandler接口实现
    bool handle(std::shared_ptr<ICommand> command) override;
    bool canHandle(const QString& commandType) const override;
    QString getName() const override { return "DeviceCommandHandler"; }
    
    /**
     * @brief 处理命令（兼容旧接口）
     * @param command 命令对象
     * @return 处理成功返回true
     */
    bool handleCommand(std::shared_ptr<ICommand> command);
    
private:
    /**
     * @brief 处理电机控制命令
     */
    bool handleControlMotor(std::shared_ptr<ICommand> command);
    
    /**
     * @brief 处理电机停止命令
     */
    bool handleMotorStop(std::shared_ptr<ICommand> command);
    
    /**
     * @brief 处理电机校准命令
     */
    bool handleMotorCalibrate(std::shared_ptr<ICommand> command);
    
    /**
     * @brief 处理油缸伸出命令
     */
    bool handleExtendCylinder(std::shared_ptr<ICommand> command);
    
    /**
     * @brief 处理油缸缩回命令
     */
    bool handleRetractCylinder(std::shared_ptr<ICommand> command);
    
    /**
     * @brief 处理油缸停止命令
     */
    bool handleCylinderStop(std::shared_ptr<ICommand> command);
    
    // 服务依赖
    MotorService* m_motorService;
    CylinderService* m_cylinderService;
};

} // namespace RCS

#endif // RCS_DEVICE_COMMAND_HANDLER_H

