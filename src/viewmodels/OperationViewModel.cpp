#include "OperationViewModel.h"

Q_LOGGING_CATEGORY(operationViewModel, "RCS.OperationViewModel")

namespace RCS {

OperationViewModel::OperationViewModel(QObject* parent)
    : QObject(parent)
    , m_controlMode(QStringLiteral("Manual"))
{
    m_statusMessage = tr("操作界面未初始化");
    qCDebug(operationViewModel) << "创建 OperationViewModel";
}

// ==================== QML 调用方法 ====================

void OperationViewModel::initialize()
{
    qCDebug(operationViewModel) << "初始化操作界面";
    setControlModeInternal(QStringLiteral("Manual"));
    setStatusMessage(tr("操作界面已初始化"));
}

void OperationViewModel::cleanup()
{
    qCDebug(operationViewModel) << "清理操作界面";
    setControlModeInternal(QStringLiteral("Manual"));
    setStatusMessage(tr("操作界面已清理"));
}

void OperationViewModel::setControlModeAuto(bool enabled)
{
    setControlModeInternal(enabled ? QStringLiteral("Auto") : QStringLiteral("Manual"));
    qCDebug(operationViewModel) << "控制模式切换为:" << m_controlMode;
}

// ==================== 私有方法 ====================

void OperationViewModel::setControlModeInternal(const QString& mode)
{
    if (m_controlMode == mode) {
        return;
    }
    m_controlMode = mode;
    emit controlModeChanged();
}

void OperationViewModel::setStatusMessage(const QString& message)
{
    if (m_statusMessage == message) {
        return;
    }
    m_statusMessage = message;
    emit statusMessageChanged();
}

} // namespace RCS
