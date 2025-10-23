#pragma once

#include "common/base/BaseQuery.h"
#include <QString>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 获取可用串口列表查询
 */
class GetAvailableSerialPortsQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetAvailableSerialPortsQuery()
        : BaseQuery("GET_AVAILABLE_SERIAL_PORTS")
    {
    }
    
    // IQuery 接口实现
    QVariantMap getParameters() const override {
        return QVariantMap(); // 无参数
    }
};

/**
 * @brief 获取串口连接信息查询
 */
class GetConnectionInfoQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetConnectionInfoQuery(const QString& connectionId)
        : BaseQuery("GET_CONNECTION_INFO")
        , m_connectionId(connectionId)
    {
    }
    
    // IQuery 接口实现
    QVariantMap getParameters() const override {
        QVariantMap params;
        params["connectionId"] = m_connectionId;
        return params;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    
private:
    QString m_connectionId;
};

/**
 * @brief 获取所有串口连接列表查询
 */
class GetAllConnectionsQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetAllConnectionsQuery()
        : BaseQuery("GET_ALL_CONNECTIONS")
    {
    }
    
    // IQuery 接口实现
    QVariantMap getParameters() const override {
        return QVariantMap(); // 无参数
    }
};

/**
 * @brief 获取串口连接统计信息查询
 */
class GetConnectionStatisticsQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetConnectionStatisticsQuery(const QString& connectionId)
        : BaseQuery("GET_CONNECTION_STATISTICS")
        , m_connectionId(connectionId)
    {
    }
    
    // IQuery 接口实现
    QVariantMap getParameters() const override {
        QVariantMap params;
        params["connectionId"] = m_connectionId;
        return params;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    
private:
    QString m_connectionId;
};

} // namespace RCS
