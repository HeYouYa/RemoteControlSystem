#include <QApplication>
#include <QQmlApplicationEngine>
#include <QLoggingCategory>

// 应用程序启动器
#include "application/bootstrap/ApplicationBootstrap.h"

Q_LOGGING_CATEGORY(mainLog, "RCS.Main")

/**
 * @brief 主函数
 */
int main(int argc, char *argv[])
{
    // 启用 Qt 虚拟键盘（必须在创建 QApplication 之前设置）
    qputenv("QT_IM_MODULE", QByteArray("qtvirtualkeyboard"));
    
    // 设置虚拟键盘支持的语言：只保留英文和中文拼音
    qputenv("QT_VIRTUALKEYBOARD_LAYOUT", QByteArray("en_US,zh_CN"));
    
    // 设置虚拟键盘缩放比例
    qputenv("QT_SCALE_FACTOR", QByteArray("1.0"));
    
    // 创建应用程序实例
    QApplication app(argc, argv);
    
    qCInfo(mainLog) << "启动远程控制系统 V2";
    
    // 创建应用程序启动器
    RCS::ApplicationBootstrap bootstrap;
    
    // 初始化应用程序核心服务
    if (!bootstrap.initialize()) {
        qCCritical(mainLog) << "应用程序初始化失败";
        return -1;
    }
    
    // 创建QML引擎
    QQmlApplicationEngine engine;
    
    // 配置QML引擎（登录前的基础配置）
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
    
    qCInfo(mainLog) << "应用程序启动完成，等待用户登录";
    
    // 运行应用程序主循环
    int result = app.exec();
    
    qCInfo(mainLog) << "应用程序退出，返回代码:" << result;
    
    // 关闭应用程序
    bootstrap.shutdown();
    
    return result;
}