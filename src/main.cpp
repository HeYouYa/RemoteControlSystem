#include <QApplication>
#include <QQmlApplicationEngine>
#include <QLoggingCategory>
#include <QAbstractSocket>

// 应用程序启动器
#include "application/ApplicationBootstrap.h"

Q_LOGGING_CATEGORY(mainLog, "RCS.Main")

/**
 * @brief 主函数
 */
int main(int argc, char *argv[])
{
    // 注册自定义元类型
    qRegisterMetaType<QAbstractSocket::SocketError>();
    
    // 创建应用程序实例
    QApplication app(argc, argv);
    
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