#include "BaseViewModel.h"

namespace RCS {

BaseViewModel::BaseViewModel(QObject* parent)
    : QObject(parent)
    , m_errorMessage()
    , m_isLoading(false)
    , m_isInitialized(false)
{
}

BaseViewModel::~BaseViewModel()
{
}

// ========== Public Slots ==========

void BaseViewModel::clearError()
{
    if (m_errorMessage.isEmpty()) {
        return;
    }
    
    m_errorMessage.clear();
    emit errorMessageChanged();
}

void BaseViewModel::initialize()
{
    if (m_isInitialized) {
        return;
    }
    
    setInitialized(true);
}

void BaseViewModel::cleanup()
{
    clearError();
    setLoadingState(false);
    setInitialized(false);
}

// ========== Protected Methods ==========

void BaseViewModel::setErrorMessage(const QString& message)
{
    if (m_errorMessage == message) {
        return;
    }
    
    m_errorMessage = message;
    emit errorMessageChanged();
}

void BaseViewModel::setLoadingState(bool loading)
{
    if (m_isLoading == loading) {
        return;
    }
    
    m_isLoading = loading;
    emit loadingStateChanged();
}

void BaseViewModel::setInitialized(bool initialized)
{
    if (m_isInitialized == initialized) {
        return;
    }
    
    m_isInitialized = initialized;
    emit initializedChanged();
}

void BaseViewModel::emitSuccess(const QString& message)
{
    clearError();
    emit operationSucceeded(message);
}

void BaseViewModel::emitFailure(const QString& message)
{
    setErrorMessage(message);
    emit operationFailed(message);
}

} // namespace RCS

