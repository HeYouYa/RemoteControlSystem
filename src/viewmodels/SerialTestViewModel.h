#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QLoggingCategory>
#include "../core/command/CommandBus.h"
#include "../core/event/EventBus.h"
#include "../core/state/StateStore.h"
#include "../infrastructure/serialport/SerialPortManager.h"
#include "../common/types/CoreTypes.h"

Q_DECLARE_LOGGING_CATEGORY(serialTestViewModel)

namespace RCS {

// 前向声明
class ICommandBus;
class IEventBus;
class IStateStore;

/**
 * @brief 串口测试工具的ViewModel
 * 
 * 提供串口参数设置、连接管理、数据收发等功能的UI绑定
 */
class SerialTestViewModel : public QObject
{
    Q_OBJECT
    
    // 串口参数属性
    Q_PROPERTY(QStringList availablePorts READ availablePorts NOTIFY availablePortsChanged)
    Q_PROPERTY(QString selectedPort READ selectedPort WRITE setSelectedPort NOTIFY selectedPortChanged)
    Q_PROPERTY(QStringList baudRates READ baudRates CONSTANT)
    Q_PROPERTY(int selectedBaudRate READ selectedBaudRate WRITE setSelectedBaudRate NOTIFY selectedBaudRateChanged)
    Q_PROPERTY(QStringList dataBits READ dataBits CONSTANT)
    Q_PROPERTY(int selectedDataBits READ selectedDataBits WRITE setSelectedDataBits NOTIFY selectedDataBitsChanged)
    Q_PROPERTY(QStringList parityOptions READ parityOptions CONSTANT)
    Q_PROPERTY(int selectedParity READ selectedParity WRITE setSelectedParity NOTIFY selectedParityChanged)
    Q_PROPERTY(QStringList stopBits READ stopBits CONSTANT)
    Q_PROPERTY(int selectedStopBits READ selectedStopBits WRITE setSelectedStopBits NOTIFY selectedStopBitsChanged)
    Q_PROPERTY(QStringList flowControlOptions READ flowControlOptions CONSTANT)
    Q_PROPERTY(int selectedFlowControl READ selectedFlowControl WRITE setSelectedFlowControl NOTIFY selectedFlowControlChanged)
    
    // 连接状态属性
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY connectionStateChanged)
    Q_PROPERTY(QString connectionStatus READ connectionStatus NOTIFY connectionStatusChanged)
    Q_PROPERTY(QString connectionId READ connectionId NOTIFY connectionIdChanged)
    
    // 数据收发属性
    Q_PROPERTY(QString sendData READ sendData WRITE setSendData NOTIFY sendDataChanged)
    Q_PROPERTY(QString receivedData READ receivedData NOTIFY receivedDataChanged)
    Q_PROPERTY(bool sendAsHex READ sendAsHex WRITE setSendAsHex NOTIFY sendAsHexChanged)
    Q_PROPERTY(bool displayAsHex READ displayAsHex WRITE setDisplayAsHex NOTIFY displayAsHexChanged)
    Q_PROPERTY(bool showParsedData READ showParsedData WRITE setShowParsedData NOTIFY showParsedDataChanged)
    Q_PROPERTY(int dataFilter READ dataFilter WRITE setDataFilter NOTIFY dataFilterChanged)  // 0=全部, 1=只接收, 2=只发送
    Q_PROPERTY(bool autoScroll READ autoScroll WRITE setAutoScroll NOTIFY autoScrollChanged)
    
    // 统计信息属性
    Q_PROPERTY(int bytesSent READ bytesSent NOTIFY statisticsChanged)
    Q_PROPERTY(int bytesReceived READ bytesReceived NOTIFY statisticsChanged)
    Q_PROPERTY(int messagesSent READ messagesSent NOTIFY statisticsChanged)
    Q_PROPERTY(int messagesReceived READ messagesReceived NOTIFY statisticsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit SerialTestViewModel(QObject* parent = nullptr);
    ~SerialTestViewModel() override;
    
    // 依赖注入
    void setCommandBus(ICommandBus* commandBus);
    void setEventBus(IEventBus* eventBus);
    void setStateStore(IStateStore* stateStore);

    // 串口参数访问器
    QStringList availablePorts() const { return m_availablePorts; }
    QString selectedPort() const { return m_selectedPort; }
    void setSelectedPort(const QString& port);
    
    QStringList baudRates() const;
    int selectedBaudRate() const { return m_selectedBaudRate; }
    void setSelectedBaudRate(int baudRate);
    
    QStringList dataBits() const;
    int selectedDataBits() const { return m_selectedDataBits; }
    void setSelectedDataBits(int dataBits);
    
    QStringList parityOptions() const;
    int selectedParity() const { return m_selectedParity; }
    void setSelectedParity(int parity);
    
    QStringList stopBits() const;
    int selectedStopBits() const { return m_selectedStopBits; }
    void setSelectedStopBits(int stopBits);
    
    QStringList flowControlOptions() const;
    int selectedFlowControl() const { return m_selectedFlowControl; }
    void setSelectedFlowControl(int flowControl);
    
    // 连接状态访问器
    bool isConnected() const { return m_isConnected; }
    QString connectionStatus() const { return m_connectionStatus; }
    QString connectionId() const { return m_connectionId; }
    
    // 数据收发访问器
    QString sendData() const { return m_sendData; }
    void setSendData(const QString& data);
    
    QString receivedData() const { return m_receivedData; }
    
    bool sendAsHex() const { return m_sendAsHex; }
    void setSendAsHex(bool asHex);
    
    bool displayAsHex() const { return m_displayAsHex; }
    void setDisplayAsHex(bool asHex);
    
    bool showParsedData() const { return m_showParsedData; }
    void setShowParsedData(bool value);
    
    int dataFilter() const { return m_dataFilter; }
    void setDataFilter(int value);
    
    bool autoScroll() const { return m_autoScroll; }
    void setAutoScroll(bool autoScroll);
    
    // 统计信息访问器
    int bytesSent() const { return m_bytesSent; }
    int bytesReceived() const { return m_bytesReceived; }
    int messagesSent() const { return m_messagesSent; }
    int messagesReceived() const { return m_messagesReceived; }
    QString lastError() const { return m_lastError; }

public slots:
    // 串口操作
    void refreshPorts();
    void connectToPort();
    void disconnectFromPort();
    
    // 数据操作
    void sendMessage();
    void clearReceived();
    void clearStatistics();
    
    // 测试功能
    void sendTestData();
    void startPeriodicTest(int intervalMs = 1000);
    void stopPeriodicTest();

signals:
    // 串口参数信号
    void availablePortsChanged();
    void selectedPortChanged();
    void selectedBaudRateChanged();
    void selectedDataBitsChanged();
    void selectedParityChanged();
    void selectedStopBitsChanged();
    void selectedFlowControlChanged();
    
    // 连接状态信号
    void connectionStateChanged();
    void connectionStatusChanged();
    void connectionIdChanged();
    
    // 数据收发信号
    void sendDataChanged();
    void receivedDataChanged();
    void sendAsHexChanged();
    void displayAsHexChanged();
    void showParsedDataChanged();
    void dataFilterChanged();
    void autoScrollChanged();
    
    // 统计信息信号
    void statisticsChanged();
    void lastErrorChanged();
    
    // 操作结果信号
    void operationResult(const QString& operation, bool success, const QString& message);

private slots:
    // 通信服务信号处理
    void onConnectionStateChanged(const QString& connectionId, ConnectionState state);
    void onMessageReceived(const QString& connectionId, const CommunicationMessage& message);
    void onMessageSent(const QString& connectionId, const QString& messageId, const QByteArray& payload, bool success);
    void onConnectionError(const QString& connectionId, const QString& error);
    
    // 定时器处理
    void onPeriodicTestTimer();
    void onStatisticsUpdateTimer();

private:
    // 初始化方法
    void initializeDefaultValues();
    void setupTimers();
    void setupEventSubscriptions();
    
    // 辅助方法
    ConnectionConfig createConnectionConfig() const;
    void updateConnectionStatus(const QString& status);
    void updateStatistics();
    void appendReceivedData(const QString& data);
    QString formatDataForDisplay(const QByteArray& data) const;
    QByteArray parseDataForSending(const QString& data) const;
    void setLastError(const QString& error);

private:
    // 核心架构组件
    ICommandBus* m_commandBus = nullptr;
    IEventBus* m_eventBus = nullptr;
    IStateStore* m_stateStore = nullptr;
    
    // 事件订阅ID
    QString m_stateChangedSubscriptionId;
    QString m_dataReceivedSubscriptionId;
    QString m_dataSentSubscriptionId;
    QString m_errorSubscriptionId;
    
    // 串口参数
    QStringList m_availablePorts;
    QString m_selectedPort;
    int m_selectedBaudRate = 9600;
    int m_selectedDataBits = 8;
    int m_selectedParity = 0;  // NoParity
    int m_selectedStopBits = 1; // OneStop
    int m_selectedFlowControl = 0; // NoFlowControl
    
    // 连接状态
    bool m_isConnected = false;
    QString m_connectionStatus = "未连接";
    QString m_connectionId;
    
    // 数据收发
    QString m_sendData;
    QString m_receivedData;
    bool m_sendAsHex = true;
    bool m_displayAsHex = true;
    bool m_showParsedData = true;  // 默认显示解析数据
    int m_dataFilter = 0;  // 0=全部显示, 1=只显示接收, 2=只显示发送
    bool m_autoScroll = true;
    
    // 统计信息
    int m_bytesSent = 0;
    int m_bytesReceived = 0;
    int m_messagesSent = 0;
    int m_messagesReceived = 0;
    QString m_lastError;
    
    // 定时器
    QTimer* m_periodicTestTimer = nullptr;
    QTimer* m_statisticsUpdateTimer = nullptr;
    QTimer* m_portRefreshTimer = nullptr;
    
    // 测试计数器
    int m_testMessageCounter = 0;
};

} // namespace RCS
