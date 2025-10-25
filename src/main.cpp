#include <QApplication>
#include <QQmlApplicationEngine>
#include <QDebug>
#include <QLoggingCategory>
#include <QDir>
#include <QStandardPaths>

// 应用程序启动器
#include "application/ApplicationBootstrap.h"
// 串口测试ViewModel
#include "viewmodels/SerialTestViewModel.h"
// 用户管理ViewModel
#include "viewmodels/LoginViewModel.h"
#include "viewmodels/UserManagementViewModel.h"
// 核心类型
#include "common/types/CoreTypes.h"
#include "application/security/SecurityPolicy.h"
#include "common/interfaces/ICommunicationService.h"

Q_LOGGING_CATEGORY(mainLog, "RCS.Main")

/**
 * @brief 设置应用程序属性
 */
void setupApplicationProperties(QApplication& app)
{
    // 设置应用程序信息
    app.setApplicationName("RemoteControlSystem_V2");
    app.setApplicationVersion("2.0.0");
    app.setOrganizationName("RCS Development Team");
    app.setOrganizationDomain("rcs.example.com");
    
    // 设置高DPI支持
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    
    qCInfo(mainLog) << "应用程序属性设置完成";
}

/**
 * @brief 配置日志系统
 */
void configureLogging()
{
    // 设置日志过滤规则
    QLoggingCategory::setFilterRules(
        "RCS.*.debug=true\n"
        "RCS.*.info=true\n"
        "RCS.*.warning=true\n"
        "RCS.*.critical=true"
    );
    
    qCInfo(mainLog) << "日志系统配置完成";
}

/**
 * @brief 打印系统信息
 */
void printSystemInfo(const QApplication& app)
{
    qCInfo(mainLog) << "=== 远程控制系统 V2 ===";
    qCInfo(mainLog) << "应用名称:" << app.applicationName();
    qCInfo(mainLog) << "应用版本:" << app.applicationVersion();
    qCInfo(mainLog) << "Qt版本:" << QT_VERSION_STR;
    qCInfo(mainLog) << "编译日期:" << __DATE__ << __TIME__;
    qCInfo(mainLog) << "工作目录:" << QDir::currentPath();
    qCInfo(mainLog) << "数据目录:" << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    qCInfo(mainLog) << "========================";
}

/**
 * @brief 注册Qt元类型
 */
void registerMetaTypes()
{
    // 注册自定义类型，使其可以在信号槽和QVariant中使用
    qRegisterMetaType<RCS::CommunicationMessage>("CommunicationMessage");
    qRegisterMetaType<RCS::CommunicationMessage>("RCS::CommunicationMessage");
    qRegisterMetaType<RCS::ConnectionConfig>("ConnectionConfig");
    qRegisterMetaType<RCS::ConnectionConfig>("RCS::ConnectionConfig");
    qRegisterMetaType<RCS::CommunicationType>("CommunicationType");
    qRegisterMetaType<RCS::CommunicationType>("RCS::CommunicationType");
    qRegisterMetaType<RCS::ConnectionState>("ConnectionState");
    qRegisterMetaType<RCS::ConnectionState>("RCS::ConnectionState");
    
    // 注册用户相关类型
    qRegisterMetaType<RCS::UserRole>("UserRole");
    qRegisterMetaType<RCS::UserRole>("RCS::UserRole");
    qRegisterMetaType<RCS::UserInfo>("UserInfo");
    qRegisterMetaType<RCS::UserInfo>("RCS::UserInfo");
    
    qCInfo(mainLog) << "Qt元类型注册完成";
}

/**
 * @brief 注册QML类型
 */
void registerQmlTypes()
{
    // 注册ViewModel为QML类型
    qmlRegisterType<RCS::LoginViewModel>("RCS", 1, 0, "LoginViewModel");
    qmlRegisterType<RCS::UserManagementViewModel>("RCS", 1, 0, "UserManagementViewModel");
    
    qCInfo(mainLog) << "QML类型注册完成";
}

/**
 * @brief 主函数
 */
int main(int argc, char *argv[])
{
    // 创建应用程序实例
    QApplication app(argc, argv);
    
    // 设置应用程序属性
    setupApplicationProperties(app);
    
    // 配置日志系统
    configureLogging();
    
    // 注册Qt元类型
    registerMetaTypes();
    
    // 注册QML类型
    registerQmlTypes();
    
    // 打印系统信息
    printSystemInfo(app);
    
    qCInfo(mainLog) << "启动远程控制系统 V2";
    
    // 创建应用程序启动器
    RCS::ApplicationBootstrap bootstrap;
    
    // 初始化应用程序
    if (!bootstrap.initialize()) {
        qCCritical(mainLog) << "应用程序初始化失败";
        return -1;
    }
    
    // 创建QML引擎
    QQmlApplicationEngine engine;
    
    // 配置QML引擎
    bootstrap.configureQmlEngine(&engine);
    
    // 加载主QML文件
    const QUrl url(QStringLiteral("qrc:/qml/main.qml"));
    
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated,
                     &app, [url](QObject *obj, const QUrl &objUrl) {
        if (!obj && url == objUrl) {
            qCCritical(mainLog) << "QML文件加载失败:" << url.toString();
            QCoreApplication::exit(-1);
        }
    }, Qt::QueuedConnection);
    
    engine.load(url);
    
    // 检查QML加载结果
    if (engine.rootObjects().isEmpty()) {
        qCCritical(mainLog) << "QML界面加载失败";
        return -1;
    }
    
    qCInfo(mainLog) << "应用程序启动完成";
    
    // 运行应用程序主循环
    int result = app.exec();
    
    qCInfo(mainLog) << "应用程序退出，返回代码:" << result;
    
    return result;
}