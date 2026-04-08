#include "SerialPortsViewModel.h"
#include "../../services/communication/CommunicationService.h"
#include <QSerialPortInfo>
#include <QJsonObject>
#include <QRegularExpression>

Q_LOGGING_CATEGORY(serialPortsViewModel, "RCS.SerialPortsViewModel")

namespace RCS {

// ========== 构造函数和析构函数 ==========

SerialPortsViewModel::SerialPortsViewModel(int maxConnections, QObject* parent)
    : BaseMultiDeviceViewModel(maxConnections, parent)
    , m_communicationService(nullptr)
{
    qCDebug(serialPortsViewModel) << "创建 SerialPortsViewModel, maxConnections:" << maxConnections;
    
    // 初始化连接ID列表
    m_connectionIds.reserve(maxConnections);
    for (int i = 0; i < maxConnections; ++i) {
        m_connectionIds.append(QString());
    }
    
    // 连接基类信号到兼容信号
    connect(this, &BaseMultiDeviceViewModel::deviceStatesChanged,
            this, &SerialPortsViewModel::serialPortStatesChanged);
    connect(this, &BaseMultiDeviceViewModel::deviceStateChanged,
            this, &SerialPortsViewModel::serialPortStateChanged);
}

SerialPortsViewModel::~SerialPortsViewModel()
{
    qCDebug(serialPortsViewModel) << "销毁 SerialPortsViewModel";
    cleanup();
}

// ========== 依赖注入 ==========

void SerialPortsViewModel::setCommunicationService(CommunicationService* service)
{
    if (m_communicationService == service) {
        return;
    }
    
    // 断开旧服务的信号连接
    if (m_communicationService) {
        disconnect(m_communicationService, nullptr, this, nullptr);
    }
    
    m_communicationService = service;
    
    // 连接新服务的信号
    if (m_communicationService) {
        connect(m_communicationService, &CommunicationService::connectionStateChanged,
                this, [this](const QString& connectionId, ConnectionState state) {
                    onConnectionStateChanged(connectionId, static_cast<int>(state));
                });
        connect(m_communicationService, &CommunicationService::connectionError,
                this, &SerialPortsViewModel::onConnectionError);
        connect(m_communicationService, &CommunicationService::messageReceived,
                this, [this](const QString& connectionId, const CommunicationMessage& message) {
                    onMessageReceived(connectionId, message.payload);
                });
    }
    
    qCDebug(serialPortsViewModel) << "CommunicationService 已注入";
}

// ========== 重写基类方法 ==========

void SerialPortsViewModel::initialize()
{
    if (!m_communicationService) {
        qCWarning(serialPortsViewModel) << "CommunicationService 未注入，无法初始化";
        emitFailure("CommunicationService 未注入");
        return;
    }
    
    // 刷新可用端口
    refreshAvailablePorts();
    
    // 调用基类初始化
    BaseMultiDeviceViewModel::initialize();
    
    qCDebug(serialPortsViewModel) << "SerialPortsViewModel 初始化完成";
}

void SerialPortsViewModel::cleanup()
{
    // 断开所有连接
    disconnectAll();
    
    // 清理连接ID
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        m_connectionIds[i].clear();
    }
    
    if (m_communicationService) {
        disconnect(m_communicationService, nullptr, this, nullptr);
    }
    
    BaseMultiDeviceViewModel::cleanup();
    qCDebug(serialPortsViewModel) << "SerialPortsViewModel 已清理";
}

void SerialPortsViewModel::refreshDevices()
{
    refreshAvailablePorts();
    setStatusMessage("串口列表已刷新");
}


// ========== Protected ==========

QVariantMap SerialPortsViewModel::createDefaultDeviceState(int deviceId) const
{
    QVariantMap state;
    state[QStringLiteral("deviceId")] = deviceId;
    state[QStringLiteral("connectionId")] = QString();
    state[QStringLiteral("isConnected")] = false;
    state[QStringLiteral("name")] = QString("串口%1").arg(deviceId);
    
    // 串口配置
    state[QStringLiteral("portName")] = QString();
    state[QStringLiteral("baudRate")] = 115200;
    state[QStringLiteral("dataBits")] = 8;
    state[QStringLiteral("stopBits")] = 1;
    state[QStringLiteral("parity")] = QStringLiteral("None");
    
    // 统计信息
    state[QStringLiteral("bytesSent")] = static_cast<qint64>(0);
    state[QStringLiteral("bytesReceived")] = static_cast<qint64>(0);
    state[QStringLiteral("packetsSent")] = 0;
    state[QStringLiteral("packetsReceived")] = 0;
    state[QStringLiteral("errorCount")] = 0;
    state[QStringLiteral("lastError")] = QString();
    
    return state;
}

// ========== 连接管理 ==========

int SerialPortsViewModel::addConnection(const QVariantMap& config)
{
    if (!m_communicationService) {
        emitFailure("通信服务未设置");
        return -1;
    }
    
    // 查找空闲槽位
    int freeIndex = -1;
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        if (m_connectionIds[i].isEmpty()) {
            freeIndex = i;
            break;
        }
    }
    
    if (freeIndex < 0) {
        emitFailure("连接数已满");
        return -1;
    }
    
    // 验证配置
    QString portName = config.value(QStringLiteral("portName")).toString();
    int baudRate = config.value(QStringLiteral("baudRate"), 115200).toInt();
    int dataBits = config.value(QStringLiteral("dataBits"), 8).toInt();
    int stopBits = config.value(QStringLiteral("stopBits"), 1).toInt();
    QString parity = config.value(QStringLiteral("parity"), QStringLiteral("None")).toString();
    
    if (portName.isEmpty()) {
        emitFailure("端口名称不能为空");
        return -1;
    }
    
    if (!isValidBaudRate(baudRate)) {
        emitFailure(QString("无效的波特率: %1").arg(baudRate));
        return -1;
    }
    
    // 创建连接配置
    ConnectionConfig connConfig;
    connConfig.type = CommunicationType::SerialPort;
    connConfig.name = QString("Serial_%1").arg(freeIndex);
    connConfig.parameters[QStringLiteral("portName")] = portName;
    connConfig.parameters[QStringLiteral("baudRate")] = baudRate;
    connConfig.parameters[QStringLiteral("dataBits")] = dataBits;
    connConfig.parameters[QStringLiteral("stopBits")] = stopBits;
    connConfig.parameters[QStringLiteral("parity")] = parity;
    
    // 创建连接
    QString connectionId = m_communicationService->createConnection(connConfig);
    if (connectionId.isEmpty()) {
        emitFailure("创建连接失败");
        return -1;
    }
    
    // 保存连接ID
    m_connectionIds[freeIndex] = connectionId;
    
    // 更新设备状态
    QVariantMap state = m_deviceStates[freeIndex].toMap();
    state[QStringLiteral("connectionId")] = connectionId;
    state[QStringLiteral("portName")] = portName;
    state[QStringLiteral("baudRate")] = baudRate;
    state[QStringLiteral("dataBits")] = dataBits;
    state[QStringLiteral("stopBits")] = stopBits;
    state[QStringLiteral("parity")] = parity;
    state[QStringLiteral("name")] = QString("串口 - %1").arg(portName);
    
    updateDeviceState(freeIndex, state);
    
    qCDebug(serialPortsViewModel) << "添加连接:" << freeIndex << connectionId << portName;
    return freeIndex;
}

bool SerialPortsViewModel::removeConnection(int index)
{
    if (!isValidIndex(index)) {
        return false;
    }
    
    QString connectionId = m_connectionIds[index];
    if (connectionId.isEmpty()) {
        return true;  // 已经是空的
    }
    
    // 先断开连接
    if (m_communicationService) {
        m_communicationService->closeConnection(connectionId);
    }
    
    // 清除连接ID
    m_connectionIds[index].clear();
    
    // 重置设备状态
    QVariantMap state = createDefaultDeviceState(index);
    updateDeviceState(index, state);
    
    updateConnectedCount();
    
    qCDebug(serialPortsViewModel) << "移除连接:" << index;
    return true;
}

bool SerialPortsViewModel::setConnectionConfig(int index, const QVariantMap& config)
{
    if (!isValidIndex(index)) {
        return false;
    }
    
    // 验证参数
    if (config.contains(QStringLiteral("baudRate"))) {
        int baudRate = config.value(QStringLiteral("baudRate")).toInt();
        if (!isValidBaudRate(baudRate)) {
            emitFailure(QString("无效的波特率: %1").arg(baudRate));
            return false;
        }
    }
    
    if (config.contains(QStringLiteral("dataBits"))) {
        int dataBits = config.value(QStringLiteral("dataBits")).toInt();
        if (!isValidDataBits(dataBits)) {
            emitFailure(QString("无效的数据位: %1").arg(dataBits));
            return false;
        }
    }
    
    if (config.contains(QStringLiteral("stopBits"))) {
        int stopBits = config.value(QStringLiteral("stopBits")).toInt();
        if (!isValidStopBits(stopBits)) {
            emitFailure(QString("无效的停止位: %1").arg(stopBits));
            return false;
        }
    }
    
    if (config.contains(QStringLiteral("parity"))) {
        QString parity = config.value(QStringLiteral("parity")).toString();
        if (!isValidParity(parity)) {
            emitFailure(QString("无效的校验位: %1").arg(parity));
            return false;
        }
    }
    
    // 更新状态
    QVariantMap state = m_deviceStates[index].toMap();
    
    for (auto it = config.constBegin(); it != config.constEnd(); ++it) {
        state[it.key()] = it.value();
    }
    
    // 更新名称
    if (config.contains(QStringLiteral("portName"))) {
        state[QStringLiteral("name")] = QString("串口 - %1").arg(config.value(QStringLiteral("portName")).toString());
    }
    
    updateDeviceState(index, state);
    
    qCDebug(serialPortsViewModel) << "更新配置:" << index;
    return true;
}

QVariantMap SerialPortsViewModel::getConnectionConfig(int index) const
{
    if (!isValidIndex(index)) {
        return QVariantMap();
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    QVariantMap config;
    
    config[QStringLiteral("portName")] = state.value(QStringLiteral("portName"));
    config[QStringLiteral("baudRate")] = state.value(QStringLiteral("baudRate"));
    config[QStringLiteral("dataBits")] = state.value(QStringLiteral("dataBits"));
    config[QStringLiteral("stopBits")] = state.value(QStringLiteral("stopBits"));
    config[QStringLiteral("parity")] = state.value(QStringLiteral("parity"));
    
    return config;
}


// ========== 连接控制 ==========

void SerialPortsViewModel::connectDevice(int index)
{
    if (!m_communicationService) {
        emitFailure("通信服务未设置");
        return;
    }
    
    if (!isValidIndex(index)) {
        emitFailure("无效的索引");
        return;
    }
    
    QString connectionId = m_connectionIds[index];
    if (connectionId.isEmpty()) {
        emitFailure("连接未配置");
        return;
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    if (state.value(QStringLiteral("isConnected")).toBool()) {
        return;  // 已连接
    }
    
    bool success = m_communicationService->connectConnection(connectionId);
    if (!success) {
        state[QStringLiteral("lastError")] = QStringLiteral("连接失败");
        state[QStringLiteral("errorCount")] = state.value(QStringLiteral("errorCount")).toInt() + 1;
        updateDeviceState(index, state);
        emitFailure(QString("串口%1连接失败").arg(index));
    }
    
    qCDebug(serialPortsViewModel) << "连接串口:" << index << connectionId;
}

void SerialPortsViewModel::disconnectDevice(int index)
{
    if (!m_communicationService) {
        emitFailure("通信服务未设置");
        return;
    }
    
    if (!isValidIndex(index)) {
        return;
    }
    
    QString connectionId = m_connectionIds[index];
    if (connectionId.isEmpty()) {
        return;
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    if (!state.value(QStringLiteral("isConnected")).toBool()) {
        return;  // 已断开
    }
    
    bool success = m_communicationService->closeConnection(connectionId);
    if (success) {
        state[QStringLiteral("isConnected")] = false;
        updateDeviceState(index, state);
        updateConnectedCount();
        emitSuccess(QString("串口%1已断开").arg(index));
    } else {
        emitFailure(QString("断开串口%1失败").arg(index));
    }
    
    qCDebug(serialPortsViewModel) << "断开串口:" << index;
}

void SerialPortsViewModel::connectAll()
{
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        if (!m_connectionIds[i].isEmpty()) {
            QVariantMap state = m_deviceStates[i].toMap();
            if (!state.value(QStringLiteral("isConnected")).toBool()) {
                connectDevice(i);
            }
        }
    }
    
    setStatusMessage("正在连接所有串口...");
}

void SerialPortsViewModel::disconnectAll()
{
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        if (!m_connectionIds[i].isEmpty()) {
            QVariantMap state = m_deviceStates[i].toMap();
            if (state.value(QStringLiteral("isConnected")).toBool()) {
                disconnectDevice(i);
            }
        }
    }
    
    setStatusMessage("已断开所有串口");
}


// ========== 数据收发 ==========

bool SerialPortsViewModel::sendData(int index, const QByteArray& data)
{
    if (!m_communicationService) {
        emitFailure("通信服务未设置");
        emit dataSent(index, data, false);
        return false;
    }
    
    if (!isValidIndex(index)) {
        emitFailure("无效的索引");
        emit dataSent(index, data, false);
        return false;
    }
    
    QString connectionId = m_connectionIds[index];
    if (connectionId.isEmpty()) {
        emitFailure("连接未配置");
        emit dataSent(index, data, false);
        return false;
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    if (!state.value(QStringLiteral("isConnected")).toBool()) {
        emitFailure("串口未连接");
        emit dataSent(index, data, false);
        return false;
    }
    
    // 构建消息
    CommunicationMessage message;
    message.messageId = QString("msg_%1").arg(QDateTime::currentMSecsSinceEpoch());
    message.type = MessageType::Data;
    message.payload = data;
    message.timestamp = QDateTime::currentDateTime();
    
    // 发送消息
    bool success = m_communicationService->sendMessage(connectionId, message);
    
    if (success) {
        // 更新发送统计
        qint64 bytesSent = state.value(QStringLiteral("bytesSent")).toLongLong() + data.size();
        int packetsSent = state.value(QStringLiteral("packetsSent")).toInt() + 1;
        state[QStringLiteral("bytesSent")] = bytesSent;
        state[QStringLiteral("packetsSent")] = packetsSent;
        updateDeviceState(index, state);
    } else {
        int errorCount = state.value(QStringLiteral("errorCount")).toInt() + 1;
        state[QStringLiteral("errorCount")] = errorCount;
        state[QStringLiteral("lastError")] = QStringLiteral("发送数据失败");
        updateDeviceState(index, state);
    }
    
    emit dataSent(index, data, success);
    return success;
}

bool SerialPortsViewModel::sendHexString(int index, const QString& hexString)
{
    // 移除空格和其他分隔符
    QString cleanHex = hexString;
    cleanHex.remove(QRegularExpression(QStringLiteral("[\\s,;:-]")));
    
    // 验证十六进制字符串
    if (cleanHex.length() % 2 != 0) {
        emitFailure("无效的十六进制字符串：长度必须为偶数");
        return false;
    }
    
    // 转换为字节数组
    QByteArray data = QByteArray::fromHex(cleanHex.toLatin1());
    
    if (data.isEmpty() && !cleanHex.isEmpty()) {
        emitFailure("无效的十六进制字符串");
        return false;
    }
    
    return sendData(index, data);
}

// ========== 私有槽函数 ==========

void SerialPortsViewModel::onConnectionStateChanged(const QString& connectionId, int state)
{
    int index = findIndexByConnectionId(connectionId);
    if (index < 0) {
        return;
    }
    
    ConnectionState connState = static_cast<ConnectionState>(state);
    bool connected = (connState == ConnectionState::Connected);
    
    QVariantMap deviceState = m_deviceStates[index].toMap();
    deviceState[QStringLiteral("isConnected")] = connected;
    updateDeviceState(index, deviceState);
    
    updateConnectedCount();
    
    if (connected) {
        emitSuccess(QString("串口%1已连接").arg(index));
    }
    
    qCDebug(serialPortsViewModel) << "连接状态变化:" << index << connected;
}

void SerialPortsViewModel::onConnectionError(const QString& connectionId, const QString& error)
{
    int index = findIndexByConnectionId(connectionId);
    if (index < 0) {
        return;
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    int errorCount = state.value(QStringLiteral("errorCount")).toInt() + 1;
    state[QStringLiteral("errorCount")] = errorCount;
    state[QStringLiteral("lastError")] = error;
    updateDeviceState(index, state);
    
    emitFailure(QString("串口%1错误: %2").arg(index).arg(error));
    qCWarning(serialPortsViewModel) << "连接错误:" << index << error;
}

void SerialPortsViewModel::onMessageReceived(const QString& connectionId, const QByteArray& data)
{
    int index = findIndexByConnectionId(connectionId);
    if (index < 0) {
        return;
    }
    
    // 更新接收统计
    QVariantMap state = m_deviceStates[index].toMap();
    qint64 bytesReceived = state.value(QStringLiteral("bytesReceived")).toLongLong() + data.size();
    int packetsReceived = state.value(QStringLiteral("packetsReceived")).toInt() + 1;
    state[QStringLiteral("bytesReceived")] = bytesReceived;
    state[QStringLiteral("packetsReceived")] = packetsReceived;
    updateDeviceState(index, state);
    
    // 发出数据接收信号
    emit dataReceived(index, data);
}


// ========== 统计管理 ==========

void SerialPortsViewModel::resetStatistics(int index)
{
    if (!isValidIndex(index)) {
        return;
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    state[QStringLiteral("bytesSent")] = static_cast<qint64>(0);
    state[QStringLiteral("bytesReceived")] = static_cast<qint64>(0);
    state[QStringLiteral("packetsSent")] = 0;
    state[QStringLiteral("packetsReceived")] = 0;
    state[QStringLiteral("errorCount")] = 0;
    state[QStringLiteral("lastError")] = QString();
    
    updateDeviceState(index, state);
    
    qCDebug(serialPortsViewModel) << "重置统计:" << index;
}

void SerialPortsViewModel::resetAllStatistics()
{
    for (int i = 0; i < m_deviceStates.size(); ++i) {
        resetStatistics(i);
    }
    
    setStatusMessage("已重置所有统计");
}

// ========== 端口扫描 ==========

void SerialPortsViewModel::refreshAvailablePorts()
{
    QStringList ports;
    
    const auto portInfos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo& info : portInfos) {
        QString portName = info.portName();
        
        // 过滤：只显示 USB 串口和真实的物理串口
        // 排除虚拟串口 (ttyS0-ttyS31 等)
        bool isUSBPort = portName.startsWith("ttyUSB") || 
                         portName.startsWith("ttyACM") ||
                         portName.startsWith("pts") || // 实验需要用到虚拟串口
                         portName.contains("USB");
        bool isRealSerialPort = info.manufacturer().length() > 0 || 
                                info.serialNumber().length() > 0;
        
        if (isUSBPort || isRealSerialPort) {
            // 返回完整路径（如 /dev/ttyUSB0）
            QString fullPath = info.systemLocation();
            if (fullPath.isEmpty()) {
                fullPath = "/dev/" + portName;
            }
            ports.append(fullPath);
        }
    }
    
    if (m_availablePorts != ports) {
        m_availablePorts = ports;
        emit availablePortsChanged();
        qCDebug(serialPortsViewModel) << "可用端口（已过滤）:" << ports;
    }
}


// ========== 配置序列化 ==========

QJsonArray SerialPortsViewModel::toJson() const
{
    QJsonArray array;
    
    for (int i = 0; i < m_deviceStates.size(); ++i) {
        if (m_connectionIds[i].isEmpty()) {
            continue;  // 跳过未配置的槽位
        }
        
        QVariantMap state = m_deviceStates[i].toMap();
        QJsonObject obj;
        
        obj[QStringLiteral("index")] = i;
        obj[QStringLiteral("connectionId")] = m_connectionIds[i];
        obj[QStringLiteral("type")] = QStringLiteral("serial");
        obj[QStringLiteral("portName")] = state.value(QStringLiteral("portName")).toString();
        obj[QStringLiteral("baudRate")] = state.value(QStringLiteral("baudRate")).toInt();
        obj[QStringLiteral("dataBits")] = state.value(QStringLiteral("dataBits")).toInt();
        obj[QStringLiteral("stopBits")] = state.value(QStringLiteral("stopBits")).toInt();
        obj[QStringLiteral("parity")] = state.value(QStringLiteral("parity")).toString();
        
        // 统计信息
        QJsonObject stats;
        stats[QStringLiteral("bytesSent")] = state.value(QStringLiteral("bytesSent")).toLongLong();
        stats[QStringLiteral("bytesReceived")] = state.value(QStringLiteral("bytesReceived")).toLongLong();
        stats[QStringLiteral("packetsSent")] = state.value(QStringLiteral("packetsSent")).toInt();
        stats[QStringLiteral("packetsReceived")] = state.value(QStringLiteral("packetsReceived")).toInt();
        stats[QStringLiteral("errorCount")] = state.value(QStringLiteral("errorCount")).toInt();
        stats[QStringLiteral("lastError")] = state.value(QStringLiteral("lastError")).toString();
        obj[QStringLiteral("statistics")] = stats;
        
        array.append(obj);
    }
    
    return array;
}

bool SerialPortsViewModel::fromJson(const QJsonArray& json)
{
    if (json.isEmpty()) {
        return true;  // 空数组是有效的
    }
    
    // 先清除所有现有连接
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        if (!m_connectionIds[i].isEmpty()) {
            removeConnection(i);
        }
    }
    
    // 恢复连接
    for (const QJsonValue& value : json) {
        if (!value.isObject()) {
            continue;
        }
        
        QJsonObject obj = value.toObject();
        
        // 验证类型
        if (obj.value(QStringLiteral("type")).toString() != QStringLiteral("serial")) {
            continue;
        }
        
        // 验证必需字段
        if (!obj.contains(QStringLiteral("portName")) || 
            !obj.contains(QStringLiteral("baudRate"))) {
            qCWarning(serialPortsViewModel) << "JSON 缺少必需字段";
            continue;
        }
        
        // 构建配置
        QVariantMap config;
        config[QStringLiteral("portName")] = obj.value(QStringLiteral("portName")).toString();
        config[QStringLiteral("baudRate")] = obj.value(QStringLiteral("baudRate")).toInt();
        config[QStringLiteral("dataBits")] = obj.value(QStringLiteral("dataBits")).toInt(8);
        config[QStringLiteral("stopBits")] = obj.value(QStringLiteral("stopBits")).toInt(1);
        config[QStringLiteral("parity")] = obj.value(QStringLiteral("parity")).toString(QStringLiteral("None"));
        
        // 验证参数
        if (!isValidBaudRate(config.value(QStringLiteral("baudRate")).toInt())) {
            qCWarning(serialPortsViewModel) << "无效的波特率";
            continue;
        }
        
        // 添加连接
        int index = addConnection(config);
        if (index < 0) {
            qCWarning(serialPortsViewModel) << "添加连接失败";
        }
    }
    
    return true;
}

// ========== 辅助方法 ==========

void SerialPortsViewModel::updateConnectionState(int index)
{
    if (!isValidIndex(index) || !m_communicationService) {
        return;
    }
    
    QString connectionId = m_connectionIds[index];
    if (connectionId.isEmpty()) {
        return;
    }
    
    ConnectionState state = m_communicationService->getConnectionState(connectionId);
    bool connected = (state == ConnectionState::Connected);
    
    QVariantMap deviceState = m_deviceStates[index].toMap();
    if (deviceState.value(QStringLiteral("isConnected")).toBool() != connected) {
        deviceState[QStringLiteral("isConnected")] = connected;
        updateDeviceState(index, deviceState);
        updateConnectedCount();
    }
}

int SerialPortsViewModel::findIndexByConnectionId(const QString& connectionId) const
{
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        if (m_connectionIds[i] == connectionId) {
            return i;
        }
    }
    return -1;
}

bool SerialPortsViewModel::isValidIndex(int index) const
{
    return index >= 0 && index < m_deviceStates.size();
}

bool SerialPortsViewModel::isValidBaudRate(int rate) const
{
    return rate >= 300 && rate <= 4000000;
}

bool SerialPortsViewModel::isValidDataBits(int bits) const
{
    return bits >= 5 && bits <= 8;
}

bool SerialPortsViewModel::isValidStopBits(int bits) const
{
    return bits >= 1 && bits <= 2;
}

bool SerialPortsViewModel::isValidParity(const QString& parity) const
{
    static const QStringList validParities = {
        QStringLiteral("None"),
        QStringLiteral("Even"),
        QStringLiteral("Odd"),
        QStringLiteral("Space"),
        QStringLiteral("Mark")
    };
    
    return validParities.contains(parity, Qt::CaseInsensitive);
}

void SerialPortsViewModel::updateConnectedCount()
{
    int count = 0;
    for (int i = 0; i < m_deviceStates.size(); ++i) {
        QVariantMap state = m_deviceStates[i].toMap();
        if (state.value(QStringLiteral("isConnected")).toBool()) {
            count++;
        }
    }
    setConnectedCount(count);
}

} // namespace RCS
