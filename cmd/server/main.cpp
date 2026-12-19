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

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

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
    QObject::connect(httpThread, &QThread::started, [httpCtx, serverConfig]() {
        httpCtx->service = new UserServiceImpl();
        httpCtx->server = new HttpServer(serverConfig.http.timeout);   // 在 HTTP 线程内创建，其 QHttpServer 归属该线程
        httpCtx->server->registerService(httpCtx->service, RegisterUserServiceRoutes);
        RegisterDocsRoutes(httpCtx->server->server());
        // 以后加角色、部门等模块只加一行
        // httpCtx->server->registerService(new RoleServiceImpl, RegisterRoleServiceRoutes);
        if (!httpCtx->server->listen(serverConfig.http.addr, serverConfig.http.port))
            qCritical() << "HTTP listen failed on" << serverConfig.http.addr << serverConfig.http.port;
    });
    QObject::connect(&app, &QCoreApplication::aboutToQuit, [httpThread, httpCtx]() {
        if (httpCtx->server) {
            QMetaObject::invokeMethod(httpCtx->server, [httpCtx]() {
                delete httpCtx->server;   httpCtx->server = nullptr;
                delete httpCtx->service;  httpCtx->service = nullptr;
            }, Qt::BlockingQueuedConnection);
        }
        httpThread->quit();
        httpThread->wait();
        delete httpThread;
    });
    httpThread->start();
#endif

    // 独立线程运行 WebSocket 服务（监听 server.ws，如 7789），与主线程解耦
    QThread *wsThread = new QThread();              // 不挂到 app 下，自行管理生命周期
    WebSocketServer *wsServer = new WebSocketServer();
    WebSocketServer::setInstance(wsServer);
    wsServer->moveToThread(wsThread);
    QObject::connect(wsThread, &QThread::started, wsServer, [wsServer, serverConfig]() {
        wsServer->start(serverConfig.ws.addr, serverConfig.ws.port, serverConfig.ws.requireSubscribe);
    });
    // 退出：先在 WS 线程内关闭 server 与所有 socket，再结束线程并等待，最后释放对象
    QObject::connect(&app, &QCoreApplication::aboutToQuit, [wsThread, wsServer]() {
        if (wsServer) {
            QMetaObject::invokeMethod(wsServer, [wsServer]() { wsServer->stop(); },
                                      Qt::BlockingQueuedConnection);
        }
        wsThread->quit();
        wsThread->wait();
        delete wsServer;
        delete wsThread;
    });
    wsThread->start();

    //开启定时任务
    JobPanel::instance().deviceParam("*/10 * * * * *");
    int exitCode = app.exec();
    // 等待线程池中的异步任务（如定时推送查询）收尾，避免退出时线程仍在等待
    QThreadPool::globalInstance()->waitForDone(3000);
    return exitCode;
}
