#ifndef RCS_BASE_VIEWMODEL_H
#define RCS_BASE_VIEWMODEL_H

#include <QObject>
#include <QString>

namespace RCS {

/**
 * @brief ViewModel 通用基类
 * 
 * 为所有 ViewModel 提供通用功能：
 * - 错误处理机制
 * - 加载状态管理
 * - 初始化/清理流程
 * - 操作成功/失败反馈
 * 
 * 所有 ViewModel 都应该继承此基类
 */
class BaseViewModel : public QObject
{
    Q_OBJECT
    
    // 错误消息
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    
    // 加载状态
    Q_PROPERTY(bool isLoading READ isLoading NOTIFY loadingStateChanged)
    
    // 初始化状态
    Q_PROPERTY(bool isInitialized READ isInitialized NOTIFY initializedChanged)
    
public:
    explicit BaseViewModel(QObject* parent = nullptr);
    virtual ~BaseViewModel();
    
    // ========== 属性访问器 ==========
    
    /**
     * @brief 获取错误消息
     */
    QString errorMessage() const { return m_errorMessage; }
    
    /**
     * @brief 获取加载状态
     */
    bool isLoading() const { return m_isLoading; }
    
    /**
     * @brief 获取初始化状态
     */
    bool isInitialized() const { return m_isInitialized; }
    
public slots:
    /**
     * @brief 清除错误消息
     */
    virtual void clearError();
    
    /**
     * @brief 初始化 ViewModel
     * 
     * 子类应该重写此方法实现具体的初始化逻辑
     * 重写时应该调用基类的 initialize()
     */
    virtual void initialize();
    
    /**
     * @brief 清理 ViewModel 资源
     * 
     * 子类应该重写此方法实现具体的清理逻辑
     * 重写时应该调用基类的 cleanup()
     */
    virtual void cleanup();
    
signals:
    /**
     * @brief 错误消息变化信号
     */
    void errorMessageChanged();
    
    /**
     * @brief 加载状态变化信号
     */
    void loadingStateChanged();
    
    /**
     * @brief 初始化状态变化信号
     */
    void initializedChanged();
    
    /**
     * @brief 操作成功信号
     * @param message 成功消息
     */
    void operationSucceeded(const QString& message);
    
    /**
     * @brief 操作失败信号
     * @param errorMessage 错误消息
     */
    void operationFailed(const QString& errorMessage);
    
protected:
    /**
     * @brief 设置错误消息
     * @param message 错误消息
     */
    void setErrorMessage(const QString& message);
    
    /**
     * @brief 设置加载状态
     * @param loading 是否正在加载
     */
    void setLoadingState(bool loading);
    
    /**
     * @brief 设置初始化状态
     * @param initialized 是否已初始化
     */
    void setInitialized(bool initialized);
    
    /**
     * @brief 发送成功消息
     * @param message 成功消息
     */
    void emitSuccess(const QString& message);
    
    /**
     * @brief 发送失败消息
     * @param message 失败消息
     */
    void emitFailure(const QString& message);
    
private:
    QString m_errorMessage;     ///< 错误消息
    bool m_isLoading;           ///< 加载状态
    bool m_isInitialized;       ///< 初始化状态
};

} // namespace RCS

#endif // RCS_BASE_VIEWMODEL_H
