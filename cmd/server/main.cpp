#include <QCoreApplication>
#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include <QThread>
#include <QThreadPool>
#include <QMetaObject>
#include <memory>


#include "../../internal/server/http_server.h"
#include "../../internal/server/websocket_server.h"
#include "../../internal/service/user/user_service.h"
#include "../../api/user/v1/user_route.h"
#include "../../internal/conf/conf.h"
#include "../../internal/data/data.h"
#include "../../internal/pkg/jwt/jwt.h"
#include "../../internal/pkg/log/logger.h"


#include "../../internal/pkg/cron/cron_scheduler.h"
#include "../../internal/pkg/cron/jobpanel.h"
#include "appcontext.h"
#include "../../internal/pkg/cache/cache_manager.h"
#include "../../api/docs/v1/docs_route.h"

// 注意：windows.h 必须放在所有 Qt/项目头之后，避免其宏（如 Method）污染 Qt 头的解析
#ifdef Q_OS_WIN
#include <windows.h>
#endif

#ifdef Q_OS_WIN
// 控制台 Ctrl+C / 关闭窗口：默认行为是直接终止进程（Qt 的 aboutToQuit 不会执行，
// 退出清理全部失效，进程被强杀导致跨线程析构崩溃）。
// 这里接管控制台事件，转为优雅退出，让 aboutToQuit 里的线程/DB 连接清理有机会执行。
static BOOL WINAPI qKratosConsoleCtrlHandler(DWORD ctrlType)
{
    Q_UNUSED(ctrlType);
    QCoreApplication::quit();   // 触发主事件循环退出 → aboutToQuit 清理
    return TRUE;                // 已处理，阻止默认强杀
}
#endif

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

#ifdef Q_OS_WIN
    SetConsoleCtrlHandler(qKratosConsoleCtrlHandler, TRUE);
#endif

    // 关键：注册自定义类型！
    qRegisterMetaType<qKratos::JWT::Claims>();

    app.setApplicationName("qKratos");
    app.setApplicationVersion("1.0.0");

    // ==================== Kratos 正宗命令行解析 ====================
    QCommandLineParser parser;
    parser.setApplicationDescription("QKratos - C++ version of Go Kratos framework");
    parser.addHelpOption();
    parser.addVersionOption();

    // 支持短参数 -c 和长参数 --config
    QCommandLineOption configOption(QStringList() << "c" << "config",
                                    "Config file path (json)",
                                    "file",
                                    "configs/config.json");
    parser.addOption(configOption);
    parser.process(app);

    QString configPath = parser.value(configOption);
    qInfo() << "Loading config from:" << QDir::cleanPath(configPath);

    // ==================== 加载配置 ====================
    if (!Config::instance()->load(configPath)) {
        qCritical() << "Failed to load config file:" << configPath;
        return -1;
    }

    // 初始化日志系统
#ifdef QT_DEBUG
#else
    QDebugLogger::instance().init();
#endif

    // 创建唯一调度器实例，生命周期由 QApplication 管理
    CronScheduler scheduler(&app);
    // 设置全局上下文（关键！）
    AppContext::instance().setScheduler(&scheduler);

    if (!DataBaseManager::instance()->connect()) {
        return -1;
    }

    auto& redisConf = Config::instance()->data().redis;
    qKratos::Cache::CacheManager::instance().init(redisConf.addr.section(':', 0, 0),
                                                   redisConf.addr.section(':', 1, 1).toUShort(),
                                                   redisConf.password, redisConf.db);

    ServerConfig serverConfig = Config::instance()->server();

    // 按配置设置业务线程池大小（<=0 用 Qt 默认 = CPU 核数），影响 HTTP 异步业务的并发度
    if (serverConfig.maxThreadCount > 0) {
        QThreadPool::globalInstance()->setMaxThreadCount(serverConfig.maxThreadCount);
        qInfo() << "Thread pool maxThreadCount =" << serverConfig.maxThreadCount;
    }

#if HTTPSERVER_INSTANCE
    HttpServer::instance().init(serverConfig.http.timeout);
    HttpServer::instance().registerService(new UserServiceImpl, RegisterUserServiceRoutes);
    if(!HttpServer::instance().listen(serverConfig.http.addr, serverConfig.http.port)){
        return -1;
    }

#else
    // HTTP 服务放到独立线程：主线程只跑事件循环/定时调度/WS 协调，不被 HTTP 业务阻塞
    struct HttpContext {
        HttpServer *server = nullptr;
        UserServiceImpl *service = nullptr;
    };
    auto httpCtx = std::make_shared<HttpContext>();
    QThread *httpThread = new QThread();
    QObject::connect(httpThread, &QThread::started, [httpCtx, httpThread, serverConfig]() {
        httpCtx->service = new UserServiceImpl();
        httpCtx->server = new HttpServer(serverConfig.http.timeout);   // 在 HTTP 线程内创建，其 QHttpServer 归属该线程
        // 关键：线程结束时在“HTTP 线程内”销毁 server（含 QHttpServer/socket），避免跨线程销毁崩溃
        QObject::connect(httpThread, &QThread::finished, httpCtx->server, &QObject::deleteLater);
        httpCtx->server->registerService(httpCtx->service, RegisterUserServiceRoutes);
        RegisterDocsRoutes(httpCtx->server->server());
        if (!httpCtx->server->listen(serverConfig.http.addr, serverConfig.http.port))
            qCritical() << "HTTP listen failed on" << serverConfig.http.addr << serverConfig.http.port;
    });
    QObject::connect(&app, &QCoreApplication::aboutToQuit, [httpThread, httpCtx]() {
        if (httpCtx->server) {
            // 在 HTTP 线程内清理其创建的线程本地 DB 连接（socket 归属该线程，必须先于线程结束移除）
            QMetaObject::invokeMethod(httpCtx->server, []() {
                DataBaseManager::instance()->cleanupThreadConnections();
            }, Qt::BlockingQueuedConnection);
        }
        httpThread->quit();
        httpThread->wait();                                     // finished → deleteLater 已在 HTTP 线程销毁 server
        delete httpCtx->service;  httpCtx->service = nullptr;   // service 非 QObject，无线程约束
        httpCtx->server = nullptr;
        delete httpThread;
    });
    httpThread->start();
#endif

    // 独立线程运行 WebSocket 服务（监听 server.ws，如 7789），与主线程解耦
    QThread *wsThread = new QThread();
    WebSocketServer *wsServer = new WebSocketServer();
    WebSocketServer::setInstance(wsServer);
    wsServer->moveToThread(wsThread);
    QObject::connect(wsThread, &QThread::started, wsServer, [wsServer, serverConfig]() {
        wsServer->start(serverConfig.ws.addr, serverConfig.ws.port, serverConfig.ws.requireSubscribe);
    });
    // 关键：线程结束时在“WS 线程内”销毁 wsServer（含 QWebSocketServer/socket）
    QObject::connect(wsThread, &QThread::finished, wsServer, &QObject::deleteLater);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, [wsThread, wsServer]() {
        // 先在 WS 线程内关闭 server 与所有客户端 socket
        QMetaObject::invokeMethod(wsServer, [wsServer]() { wsServer->stop(); },
                                  Qt::BlockingQueuedConnection);
        wsThread->quit();
        wsThread->wait();
        delete wsThread;   // wsServer 由 finished→deleteLater 在 WS 线程销毁
    });
    wsThread->start();

    //开启定时任务
    JobPanel::instance().deviceParam("*/10 * * * * *");
    int exitCode = app.exec();
    // 等待线程池中的异步任务（如定时推送查询）收尾，避免退出时线程仍在等待
    QThreadPool::globalInstance()->waitForDone(3000);
    return exitCode;
}
