#pragma once

#include "ServiceContainer.h"
#include <QMetaMethod>
#include <QMetaObject>

namespace RCS {

// 前向声明
class IEventBus;
class IStateStore;
class ICommandBus;
class IQueryBus;
class LogService;
class UserService;
class MotorService;
class CylinderService;
class JoystickService;
class CommunicationService;
class ICommunicationService;
class PermissionManager;
class ConfigurationManager;
class ErrorManager;
class UserRepository;
class LogRepository;
class LoginViewModel;
class UserManagementViewModel;
class LogViewModel;
class JoystickViewModel;

// ==================== SFINAE检测宏 ====================
// 通用宏：自动生成setter方法检测结构
#define HAS_SETTER(ServiceType) \
template<typename T> \
struct has_set##ServiceType { \
    template<typename U> \
    static auto test(U* p) -> decltype(p->set##ServiceType(nullptr), std::true_type()); \
    template<typename> \
    static std::false_type test(...); \
    static constexpr bool value = decltype(test<T>(nullptr))::value; \
}

// 核心架构服务
HAS_SETTER(EventBus);
HAS_SETTER(StateStore);
HAS_SETTER(CommandBus);
HAS_SETTER(QueryBus);

// 应用层服务
HAS_SETTER(LogService);
HAS_SETTER(PermissionManager);
HAS_SETTER(ConfigurationManager);
HAS_SETTER(ErrorManager);

// 领域服务
HAS_SETTER(CommunicationService);
HAS_SETTER(MotorService);
HAS_SETTER(CylinderService);
HAS_SETTER(UserService);
HAS_SETTER(JoystickService);

// Repository
HAS_SETTER(UserRepository);
HAS_SETTER(LogRepository);

#undef HAS_SETTER

// ==================== 辅助宏：自动注入逻辑 ====================
#define AUTO_INJECT(ServiceType, InterfaceType) \
    if constexpr (has_set##ServiceType<T>::value) { \
        QString typeName = getTypeName<InterfaceType>(); \
        auto it = m_services.find(typeName); \
        if (it != m_services.end()) { \
            auto ptr = std::static_pointer_cast<InterfaceType>(it.value()); \
            service->set##ServiceType(ptr.get()); \
            qDebug() << "  ✓ 自动注入" << #ServiceType; \
            injectedCount++; \
        } \
    }

template<typename T>
void ServiceContainer::injectCommonDependencies(T* service) {
    if (!service) {
        return;
    }
    
    QString typeName = getTypeName<T>();
    qDebug() << "🔧 开始为服务注入依赖:" << typeName;
    
    int injectedCount = 0;
    
    // ==================== 核心架构服务 ====================
    AUTO_INJECT(EventBus, IEventBus);
    AUTO_INJECT(StateStore, IStateStore);
    AUTO_INJECT(CommandBus, ICommandBus);
    AUTO_INJECT(QueryBus, IQueryBus);
    
    // ==================== 应用层服务 ====================
    AUTO_INJECT(LogService, LogService);
    AUTO_INJECT(PermissionManager, PermissionManager);
    AUTO_INJECT(ConfigurationManager, ConfigurationManager);
    AUTO_INJECT(ErrorManager, ErrorManager);
    
    // ==================== 领域服务 ====================
    AUTO_INJECT(CommunicationService, ICommunicationService);
    AUTO_INJECT(MotorService, MotorService);
    AUTO_INJECT(CylinderService, CylinderService);
    AUTO_INJECT(UserService, UserService);
    AUTO_INJECT(JoystickService, JoystickService);
    
    // ==================== Repository ====================
    AUTO_INJECT(UserRepository, UserRepository);
    AUTO_INJECT(LogRepository, LogRepository);
    
    qDebug() << "✅ 依赖注入完成:" << typeName << "，共注入" << injectedCount << "个依赖";
}

#undef AUTO_INJECT

} // namespace RCS

