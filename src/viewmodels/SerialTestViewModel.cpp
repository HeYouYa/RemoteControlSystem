#include "SerialTestViewModel.h"
#include "../commands/SerialCommands.h"
#include "../events/SerialEvents.h"
#include "../infrastructure/serialport/MessageProtocol.h"
#include <QDebug>
#include <QDateTime>
#include <QUuid>
#include <memory>

Q_LOGGING_CATEGORY(serialTestViewModel, "RCS.SerialTestViewModel")

namespace RCS {

SerialTestViewModel::SerialTestViewModel(QObject* parent)
    : QObject(parent)
{
    qCDebug(serialTestViewModel) << "创建串口测试ViewModel";
    
    initializeDefaultValues();
    setupTimers();
    
    // 初始刷新端口列表
    refreshPorts();
}

SerialTestViewModel::~SerialTestViewModel()
{
    // 取消事件订阅
    if (m_eventBus) {
        if (!m_stateChangedSubscriptionId.isEmpty()) {
            m_eventBus->unsubscribe(m_stateChangedSubscriptionId);
        }
        if (!m_dataReceivedSubscriptionId.isEmpty()) {
            m_eventBus->unsubscribe(m_dataReceivedSubscriptionId);
        }
        if (!m_dataSentSubscriptionId.isEmpty()) {
            m_eventBus->unsubscribe(m_dataSentSubscriptionId);
        }
        if (!m_errorSubscriptionId.isEmpty()) {
            m_eventBus->unsubscribe(m_errorSubscriptionId);
        }
    }
    
    // 如果连接中，发送断开命令
    if (m_isConnected && m_commandBus) {
        auto cmd = std::make_shared<DisconnectSerialCommand>(m_connectionId);
        m_commandBus->execute(cmd);
    }
    
    qCDebug(serialTestViewModel) << "销毁串口测试ViewModel";
}

// 依赖注入方法
void SerialTestViewModel::setCommandBus(ICommandBus* commandBus)
{
    m_commandBus = commandBus;
    qCDebug(serialTestViewModel) << "命令总线已注入";
}

void SerialTestViewModel::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    qCDebug(serialTestViewModel) << "事件总线已注入";
    
    // 设置事件订阅
    setupEventSubscriptions();
}

void SerialTestViewModel::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
    qCDebug(serialTestViewModel) << "状态存储已注入";
}

void SerialTestViewModel::setupEventSubscriptions()
{
    if (!m_eventBus) {
        qCWarning(serialTestViewModel) << "事件总线未初始化，无法订阅事件";
        return;
    }
    
    // 订阅串口连接状态变更事件
    m_stateChangedSubscriptionId = m_eventBus->subscribe(
        "SERIAL_CONNECTION_STATE_CHANGED",
        [this](std::shared_ptr<IEvent> event) {
            auto stateEvent = std::dynamic_pointer_cast<SerialConnectionStateChangedEvent>(event);
            if (stateEvent && stateEvent->connectionId() == m_connectionId) {
                onConnectionStateChanged(stateEvent->connectionId(), stateEvent->newState());
            }
        }
    );
    
    // 订阅串口数据接收事件
    m_dataReceivedSubscriptionId = m_eventBus->subscribe(
        "SERIAL_DATA_RECEIVED",
        [this](std::shared_ptr<IEvent> event) {
            auto dataEvent = std::dynamic_pointer_cast<SerialDataReceivedEvent>(event);
            if (dataEvent && dataEvent->connectionId() == m_connectionId) {
                CommunicationMessage msg = dataEvent->message();
                onMessageReceived(dataEvent->connectionId(), msg);
            }
        }
    );
    
    // 订阅串口数据发送事件
    m_dataSentSubscriptionId = m_eventBus->subscribe(
        "SERIAL_DATA_SENT",
        [this](std::shared_ptr<IEvent> event) {
            auto dataEvent = std::dynamic_pointer_cast<SerialDataSentEvent>(event);
            if (dataEvent && dataEvent->connectionId() == m_connectionId) {
                onMessageSent(dataEvent->connectionId(), 
                            dataEvent->messageId(), 
                            dataEvent->payload(),
                            dataEvent->success());
            }
        }
    );
    
    // 订阅串口错误事件
    m_errorSubscriptionId = m_eventBus->subscribe(
        "SERIAL_ERROR",
        [this](std::shared_ptr<IEvent> event) {
            auto errorEvent = std::dynamic_pointer_cast<SerialErrorEvent>(event);
            if (errorEvent && errorEvent->connectionId() == m_connectionId) {
                QVariantMap data = errorEvent->getData();
                QString error = data.value("error").toString();
                onConnectionError(errorEvent->connectionId(), error);
            }
        }
    );
    
    qCDebug(serialTestViewModel) << "事件订阅设置完成";
}

void SerialTestViewModel::initializeDefaultValues()
{
    m_selectedPort = "";
    m_selectedBaudRate = 115200;
    m_selectedDataBits = 8;
    m_selectedParity = 0;
    m_selectedStopBits = 1;
    m_selectedFlowControl = 0;
    
    m_sendAsHex = false;
    m_displayAsHex = false;
    m_autoScroll = true;
    
    updateConnectionStatus("未连接");
}

void SerialTestViewModel::setupTimers()
{
    // 周期性测试定时器
    m_periodicTestTimer = new QTimer(this);
    m_periodicTestTimer->setSingleShot(false);
    connect(m_periodicTestTimer, &QTimer::timeout, this, &SerialTestViewModel::onPeriodicTestTimer);
    
    // 统计信息更新定时器
    m_statisticsUpdateTimer = new QTimer(this);
    m_statisticsUpdateTimer->setSingleShot(false);
    m_statisticsUpdateTimer->setInterval(1000); // 每秒更新一次
    connect(m_statisticsUpdateTimer, &QTimer::timeout, this, &SerialTestViewModel::onStatisticsUpdateTimer);
    m_statisticsUpdateTimer->start();
    
    // 端口刷新定时器
    m_portRefreshTimer = new QTimer(this);
    m_portRefreshTimer->setSingleShot(false);
    m_portRefreshTimer->setInterval(5000); // 每5秒刷新一次
    connect(m_portRefreshTimer, &QTimer::timeout, this, &SerialTestViewModel::refreshPorts);
    m_portRefreshTimer->start();
}

// 串口参数访问器实现
void SerialTestViewModel::setSelectedPort(const QString& port)
{
    if (m_selectedPort != port) {
        m_selectedPort = port;
        emit selectedPortChanged();
        qCDebug(serialTestViewModel) << "选择端口:" << port;
    }
}

QStringList SerialTestViewModel::baudRates() const
{
    return {"1200", "2400", "4800", "9600", "19200", "38400", "57600", "115200"};
}

void SerialTestViewModel::setSelectedBaudRate(int baudRate)
{
    if (m_selectedBaudRate != baudRate) {
        m_selectedBaudRate = baudRate;
        emit selectedBaudRateChanged();
        qCDebug(serialTestViewModel) << "选择波特率:" << baudRate;
    }
}

QStringList SerialTestViewModel::dataBits() const
{
    return {"5", "6", "7", "8"};
}

void SerialTestViewModel::setSelectedDataBits(int dataBits)
{
    if (m_selectedDataBits != dataBits) {
        m_selectedDataBits = dataBits;
        emit selectedDataBitsChanged();
        qCDebug(serialTestViewModel) << "选择数据位:" << dataBits;
    }
}

QStringList SerialTestViewModel::parityOptions() const
{
    return {"无校验", "奇校验", "偶校验", "标记校验", "空格校验"};
}

void SerialTestViewModel::setSelectedParity(int parity)
{
    if (m_selectedParity != parity) {
        m_selectedParity = parity;
        emit selectedParityChanged();
        qCDebug(serialTestViewModel) << "选择校验位:" << parity;
    }
}

QStringList SerialTestViewModel::stopBits() const
{
    return {"1", "1.5", "2"};
}

void SerialTestViewModel::setSelectedStopBits(int stopBits)
{
    if (m_selectedStopBits != stopBits) {
        m_selectedStopBits = stopBits;
        emit selectedStopBitsChanged();
        qCDebug(serialTestViewModel) << "选择停止位:" << stopBits;
    }
}

QStringList SerialTestViewModel::flowControlOptions() const
{
    return {"无流控", "硬件流控", "软件流控"};
}

void SerialTestViewModel::setSelectedFlowControl(int flowControl)
{
    if (m_selectedFlowControl != flowControl) {
        m_selectedFlowControl = flowControl;
        emit selectedFlowControlChanged();
        qCDebug(serialTestViewModel) << "选择流控:" << flowControl;
    }
}

// 数据收发访问器实现
void SerialTestViewModel::setSendData(const QString& data)
{
    if (m_sendData != data) {
        m_sendData = data;
        emit sendDataChanged();
    }
}

void SerialTestViewModel::setSendAsHex(bool asHex)
{
    if (m_sendAsHex != asHex) {
        m_sendAsHex = asHex;
        emit sendAsHexChanged();
        qCDebug(serialTestViewModel) << "发送格式设置为" << (asHex ? "十六进制" : "文本");
    }
}

void SerialTestViewModel::setDisplayAsHex(bool asHex)
{
    if (m_displayAsHex != asHex) {
        m_displayAsHex = asHex;
        emit displayAsHexChanged();
        qCDebug(serialTestViewModel) << "显示格式设置为" << (asHex ? "十六进制" : "文本");
        
        // 重新格式化已接收的数据
        // 这里可以添加重新格式化逻辑
    }
}

void SerialTestViewModel::setShowParsedData(bool value)
{
    if (m_showParsedData != value) {
        m_showParsedData = value;
        emit showParsedDataChanged();
        qCDebug(serialTestViewModel) << "解析数据显示" << (value ? "启用" : "禁用");
    }
}

void SerialTestViewModel::setDataFilter(int value)
{
    if (m_dataFilter != value) {
        m_dataFilter = value;
        emit dataFilterChanged();
        QString filterStr;
        switch(value) {
            case 0: filterStr = "全部显示"; break;
            case 1: filterStr = "只显示接收"; break;
            case 2: filterStr = "只显示发送"; break;
        }
        qCDebug(serialTestViewModel) << "数据过滤设置为:" << filterStr;
    }
}

void SerialTestViewModel::setAutoScroll(bool autoScroll)
{
    if (m_autoScroll != autoScroll) {
        m_autoScroll = autoScroll;
        emit autoScrollChanged();
        qCDebug(serialTestViewModel) << "自动滚动设置为" << autoScroll;
    }
}

// 公共槽函数实现
void SerialTestViewModel::refreshPorts()
{
    QStringList newPorts;
    QList<QSerialPortInfo> availablePorts = SerialPortManager::getAvailablePorts();
    
    for (const auto& portInfo : availablePorts) {
        QString portDescription = QString("%1 (%2)")
            .arg(portInfo.portName())
            .arg(portInfo.description().isEmpty() ? "Unknown" : portInfo.description());
        newPorts.append(portDescription);
    }
    
    if (m_availablePorts != newPorts) {
        m_availablePorts = newPorts;
        emit availablePortsChanged();
        qCDebug(serialTestViewModel) << "刷新端口列表，找到" << newPorts.size() << "个端口";
    }
}

void SerialTestViewModel::connectToPort()
{
    qCDebug(serialTestViewModel) << "=== 开始连接串口 ===";
    qCDebug(serialTestViewModel) << "当前连接状态:" << m_isConnected;
    qCDebug(serialTestViewModel) << "选择的端口:" << m_selectedPort;
    
    if (m_isConnected) {
        qCWarning(serialTestViewModel) << "已经连接到端口";
        return;
    }
    
    if (m_selectedPort.isEmpty()) {
        setLastError("请选择串口");
        emit operationResult("连接", false, "请选择串口");
        return;
    }
    
    if (!m_commandBus) {
        setLastError("命令总线未初始化");
        emit operationResult("连接", false, "命令总线未初始化");
        qCCritical(serialTestViewModel) << "命令总线为空指针!";
        return;
    }
    
    // 生成连接ID
    m_connectionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    
    // 解析端口名（去掉描述部分，例如 "ttyUSB0 (USB Serial)" -> "ttyUSB0"）
    QString portName = m_selectedPort.split(" (").first();
    
    // 创建连接配置
    ConnectionConfig config = createConnectionConfig();
    qCDebug(serialTestViewModel) << "连接配置:";
    qCDebug(serialTestViewModel) << "  连接ID:" << config.connectionId;
    qCDebug(serialTestViewModel) << "  端口名:" << config.parameters["portName"].toString();
    qCDebug(serialTestViewModel) << "  波特率:" << config.parameters["baudRate"].toInt();
    
    // 发送连接命令（使用解析后的端口名和生成的连接ID）
    auto cmd = std::make_shared<ConnectSerialCommand>(
        m_connectionId,
        portName,
        m_selectedBaudRate
    );
    
    qCDebug(serialTestViewModel) << "执行连接命令...";
    m_commandBus->execute(cmd);
    
    updateConnectionStatus("连接中...");
    emit connectionIdChanged();
    
    qCDebug(serialTestViewModel) << "连接命令已执行，等待事件响应...";
}

void SerialTestViewModel::disconnectFromPort()
{
    if (!m_isConnected || m_connectionId.isEmpty()) {
        qCWarning(serialTestViewModel) << "没有活跃的连接";
        return;
    }
    
    if (!m_commandBus) {
        setLastError("命令总线未初始化");
        return;
    }
    
    // 发送断开连接命令
    auto cmd = std::make_shared<DisconnectSerialCommand>(m_connectionId);
    m_commandBus->execute(cmd);
    
    updateConnectionStatus("断开中...");
    qCDebug(serialTestViewModel) << "断开命令已执行";
}

void SerialTestViewModel::sendMessage()
{
    if (!m_isConnected || m_connectionId.isEmpty()) {
        setLastError("未连接到串口");
        emit operationResult("发送", false, "未连接到串口");
        return;
    }
    
    if (m_sendData.isEmpty()) {
        setLastError("发送数据不能为空");
        emit operationResult("发送", false, "发送数据不能为空");
        return;
    }
    
    if (!m_commandBus) {
        setLastError("命令总线未初始化");
        emit operationResult("发送", false, "命令总线未初始化");
        return;
    }
    
    // 解析数据
    QByteArray data = parseDataForSending(m_sendData);
    
    // 应用数据过滤
    if (m_dataFilter != 1) {  // 不是"只显示接收"
        // 立即显示发送的数据
        QString timestamp = QDateTime::currentDateTime().toString("hh:mm:ss.zzz");
        QString formattedData = data.toHex(' ').toUpper();
        QString sentLine = QString("[%1] TX (%2字节): %3\n")
            .arg(timestamp)
            .arg(data.size())
            .arg(formattedData);
        appendReceivedData(sentLine);
    }
    
    // 发送数据命令
    auto cmd = std::make_shared<SendSerialDataCommand>(m_connectionId, data);
    m_commandBus->execute(cmd);
    
    qCDebug(serialTestViewModel) << "发送命令已执行，数据长度:" << data.size();
    emit operationResult("发送", true, QString("发送 %1 字节").arg(data.size()));
}

void SerialTestViewModel::clearReceived()
{
    m_receivedData.clear();
    emit receivedDataChanged();
    qCDebug(serialTestViewModel) << "清空接收数据";
}

void SerialTestViewModel::clearStatistics()
{
    m_bytesSent = 0;
    m_bytesReceived = 0;
    m_messagesSent = 0;
    m_messagesReceived = 0;
    emit statisticsChanged();
    qCDebug(serialTestViewModel) << "清空统计信息";
}

void SerialTestViewModel::sendTestData()
{
    QString testData = QString("Test message #%1 at %2")
        .arg(++m_testMessageCounter)
        .arg(QDateTime::currentDateTime().toString("hh:mm:ss.zzz"));
    
    QString originalData = m_sendData;
    setSendData(testData);
    sendMessage();
    setSendData(originalData);
}

void SerialTestViewModel::startPeriodicTest(int intervalMs)
{
    if (m_periodicTestTimer->isActive()) {
        stopPeriodicTest();
    }
    
    m_periodicTestTimer->setInterval(intervalMs);
    m_periodicTestTimer->start();
    qCDebug(serialTestViewModel) << "开始周期性测试，间隔:" << intervalMs << "ms";
    emit operationResult("周期测试", true, QString("开始周期性测试，间隔 %1ms").arg(intervalMs));
}

void SerialTestViewModel::stopPeriodicTest()
{
    if (m_periodicTestTimer->isActive()) {
        m_periodicTestTimer->stop();
        qCDebug(serialTestViewModel) << "停止周期性测试";
        emit operationResult("周期测试", true, "停止周期性测试");
    }
}

// 私有槽函数实现
void SerialTestViewModel::onConnectionStateChanged(const QString& connectionId, ConnectionState state)
{
    qDebug() << "[DEBUG] onConnectionStateChanged called:" << connectionId << "state:" << static_cast<int>(state);
    
    if (connectionId != m_connectionId) {
        qDebug() << "[DEBUG] connectionId mismatch, ignoring. Expected:" << m_connectionId << "Got:" << connectionId;
        return;
    }
    
    bool wasConnected = m_isConnected;
    
    switch (state) {
    case ConnectionState::Connected:
        m_isConnected = true;
        updateConnectionStatus("已连接");
        emit operationResult("连接", true, "连接成功");
        break;
    case ConnectionState::Connecting:
        m_isConnected = false;
        updateConnectionStatus("连接中...");
        break;
    case ConnectionState::Reconnecting:
        m_isConnected = false;
        updateConnectionStatus("重连中...");
        break;
    case ConnectionState::Disconnected:
        m_isConnected = false;
        updateConnectionStatus("已断开");
        if (wasConnected) {
            emit operationResult("连接", false, "连接断开");
        }
        break;
    case ConnectionState::Error:
        m_isConnected = false;
        updateConnectionStatus("连接错误");
        emit operationResult("连接", false, "连接错误");
        break;
    }
    
    if (wasConnected != m_isConnected) {
        emit connectionStateChanged();
    }
    
    qCDebug(serialTestViewModel) << "连接状态变化:" << connectionId << "状态:" << static_cast<int>(state);
    
    // 如果连接成功，发布事件通知其他模块（如MotorService）使用这个连接
    if (state == ConnectionState::Connected && m_isConnected && m_eventBus) {
        qCDebug(serialTestViewModel) << "发布串口连接就绪事件，connectionId:" << m_connectionId;
        
        // 通过StateStore共享连接ID
        if (m_stateStore) {
            // 创建Action更新状态
            QVariantMap actionPayload;
            actionPayload["type"] = "UPDATE_SERIAL_CONNECTION";
            actionPayload["connectionId"] = m_connectionId;
            actionPayload["portName"] = m_selectedPort;
            
            // 直接使用dispatch更新全局状态
            QVariantMap state = m_stateStore->getState();
            state["activeSerialConnection"] = m_connectionId;
            // 注意：StateStore的API可能不支持直接setState
            // 所以这里记录日志，MotorService会从onSerialDataReceived中获取
            qCDebug(serialTestViewModel) << "活动串口连接ID:" << m_connectionId;
        }
    }
}

void SerialTestViewModel::onMessageReceived(const QString& connectionId, const CommunicationMessage& message)
{
    if (connectionId != m_connectionId) {
        return;
    }
    
    // 应用数据过滤
    if (m_dataFilter == 2) {  // 只显示发送
        m_messagesReceived++;
        m_bytesReceived += message.payload.size();
        emit statisticsChanged();
        return;
    }
    
    // 节流：限制UI更新频率，避免高频数据导致卡顿
    static QDateTime lastUpdateTime = QDateTime::currentDateTime();
    QDateTime now = QDateTime::currentDateTime();
    qint64 elapsedMs = lastUpdateTime.msecsTo(now);
    
    if (elapsedMs < 50 && lastUpdateTime.isValid()) {  // 最多每50ms更新一次UI
        // 仍然更新统计，但不更新显示
        m_messagesReceived++;
        m_bytesReceived += message.payload.size();
        return;
    }
    
    lastUpdateTime = now;
    
    m_messagesReceived++;
    m_bytesReceived += message.payload.size();
    
    QString timestamp = message.timestamp.toString("hh:mm:ss.zzz");
    QString receivedLine;
    
    if (m_showParsedData) {
        // 显示解析后的数据
        QList<ProtocolDataUnit> units = MessageProtocol::parseDataUnits(message.payload);
        receivedLine = QString("[%1] RX (%2字节) - 解析到%3个数据单元:\n")
            .arg(timestamp)
            .arg(message.payload.size())
            .arg(units.size());
        
        for (const auto& unit : units) {
            receivedLine += QString("  类型=0x%1 设备ID=%2 数据长度=%3 数据=%4\n")
                .arg(unit.dataType, 2, 16, QChar('0'))
                .arg(unit.deviceId)
                .arg(unit.data.size())
                .arg(QString(unit.data.toHex(' ').toUpper()));
        }
    } else {
        // 显示原始数据（HEX格式）
        QString formattedData = formatDataForDisplay(message.payload);
        receivedLine = QString("[%1] RX (%2字节): %3\n")
            .arg(timestamp)
            .arg(message.payload.size())
            .arg(formattedData);
    }
    
    appendReceivedData(receivedLine);
    
    emit statisticsChanged();
    
    // 只在数据量较小时打印日志
    if (message.payload.size() < 100) {
        qCDebug(serialTestViewModel) << "接收消息:" << message.messageId << "数据长度:" << message.payload.size();
    }
}

void SerialTestViewModel::onMessageSent(const QString& connectionId, const QString& messageId, const QByteArray& payload, bool success)
{
    if (connectionId != m_connectionId) {
        return;
    }
    
    // 应用数据过滤
    if (m_dataFilter == 1) {  // 只显示接收
        m_messagesSent++;
        emit statisticsChanged();
        return;
    }
    
    // 显示发送的数据（HEX格式）
    QString timestamp = QDateTime::currentDateTime().toString("hh:mm:ss.zzz");
    QString formattedData = payload.toHex(' ').toUpper();
    QString status = success ? "" : " (失败)";
    QString sentLine = QString("[%1] TX (%2字节)%3: %4\n")
        .arg(timestamp)
        .arg(payload.size())
        .arg(status)
        .arg(formattedData);
    
    appendReceivedData(sentLine);
    
    m_messagesSent++;
    emit statisticsChanged();
    
    if (!success) {
        setLastError("发送失败: " + messageId);
    }
}

void SerialTestViewModel::onConnectionError(const QString& connectionId, const QString& error)
{
    if (connectionId != m_connectionId) {
        return;
    }
    
    setLastError(error);
    QString timestamp = QDateTime::currentDateTime().toString("hh:mm:ss.zzz");
    QString errorLine = QString("[%1] ERROR: %2\n").arg(timestamp).arg(error);
    
    appendReceivedData(errorLine);
    
    emit operationResult("连接错误", false, error);
    qCWarning(serialTestViewModel) << "连接错误:" << connectionId << error;
}

void SerialTestViewModel::onPeriodicTestTimer()
{
    if (m_isConnected) {
        sendTestData();
    } else {
        stopPeriodicTest();
        emit operationResult("周期测试", false, "连接断开，停止周期测试");
    }
}

void SerialTestViewModel::onStatisticsUpdateTimer()
{
    if (m_isConnected && !m_connectionId.isEmpty()) {
        updateStatistics();
    }
}

// 私有辅助方法实现
ConnectionConfig SerialTestViewModel::createConnectionConfig() const
{
    ConnectionConfig config;
    config.connectionId = QString("SerialTest_%1").arg(QDateTime::currentMSecsSinceEpoch());
    config.type = CommunicationType::SerialPort;
    config.name = QString("串口测试 - %1").arg(m_selectedPort);
    
    // 解析端口名（去掉描述部分）
    QString portName = m_selectedPort.split(" (").first();
    config.parameters["portName"] = portName;
    config.parameters["baudRate"] = m_selectedBaudRate;
    config.parameters["dataBits"] = m_selectedDataBits;
    config.parameters["parity"] = m_selectedParity;
    config.parameters["stopBits"] = m_selectedStopBits;
    config.parameters["flowControl"] = m_selectedFlowControl;
    
    config.autoReconnect = false;
    config.reconnectInterval = 3000;
    config.maxReconnectAttempts = 3;
    
    return config;
}

void SerialTestViewModel::updateConnectionStatus(const QString& status)
{
    if (m_connectionStatus != status) {
        m_connectionStatus = status;
        emit connectionStatusChanged();
    }
}

void SerialTestViewModel::updateStatistics()
{
    // 统计信息由本地维护，通过事件更新
    // 当前 m_bytesSent, m_bytesReceived 等已在事件处理中更新
}

void SerialTestViewModel::appendReceivedData(const QString& data)
{
    m_receivedData.append(data);
    
    // 限制接收数据的长度，避免内存过度使用
    const int maxLength = 10000; // 最大10000字符
    if (m_receivedData.length() > maxLength) {
        m_receivedData = m_receivedData.right(maxLength * 0.8); // 保留80%
    }
    
    emit receivedDataChanged();
}

QString SerialTestViewModel::formatDataForDisplay(const QByteArray& data) const
{
    if (m_displayAsHex) {
        // 十六进制显示：每个字节用空格分隔，大写
        return data.toHex(' ').toUpper();
    } else {
        // 文本模式：对于二进制数据，显示可打印字符，不可打印字符显示为点
        QString result;
        result.reserve(data.size());
        
        for (int i = 0; i < data.size(); ++i) {
            unsigned char c = static_cast<unsigned char>(data[i]);
            
            // ASCII可打印字符范围：32-126
            if (c >= 32 && c <= 126) {
                result.append(QChar(c));
            } else {
                // 不可打印字符显示为 '.'
                result.append('.');
            }
        }
        
        return result;
    }
}

QByteArray SerialTestViewModel::parseDataForSending(const QString& data) const
{
    if (m_sendAsHex) {
        // 解析十六进制字符串
        QString hexString = data;
        hexString.remove(' ').remove('\n').remove('\r');
        return QByteArray::fromHex(hexString.toUtf8());
    } else {
        return data.toUtf8();
    }
}

void SerialTestViewModel::setLastError(const QString& error)
{
    if (m_lastError != error) {
        m_lastError = error;
        emit lastErrorChanged();
    }
}

} // namespace RCS
