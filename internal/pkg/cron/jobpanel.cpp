#include "jobpanel.h"

#include <QJsonDocument>
#include <QDebug>
#include <QtConcurrent>
#include <QThreadPool>
#include <QMetaObject>

#include "../../../internal/server/websocket_server.h"
#include "../../../internal/biz/user/user_biz.h"

// 专用单线程池：定时推送串行执行、复用同一工作线程（从而复用其线程本地 DB 连接），
// 避免每轮重建连接，也避免多个线程各自占用一条连接。
static QThreadPool* deviceParamPool()
{
    static QThreadPool pool;
    static const bool inited = []() { pool.setMaxThreadCount(1); return true; }();
    Q_UNUSED(inited);
    return &pool;
}

void JobPanel::deviceParam(QString cronExpr)
{
    auto* scheduler = AppContext::instance().scheduler();

    if (!scheduler) return;

    if (!m_sDeviceParamId.isEmpty()) {
        return;
    }

    m_sDeviceParamId = scheduler->addJob(cronExpr.toStdString(), [=]() {
        // 线程池异步执行 DB 查询；WebSocket 发送经 WebSocketServer 切回其所属线程，线程安全
        QtConcurrent::run(deviceParamPool(), [=]() {
            WebSocketServer* ws = WebSocketServer::instance();
            if (!ws) return;

            const auto clients = ws->snapshot();
            // 仅在客户端数量变化时打印，避免每 10 秒刷屏
            static int s_lastClientCount = -1;
            if (clients.size() != s_lastClientCount) {
                qDebug() << "ws client count =" << clients.size();
                s_lastClientCount = clients.size();
            }

            for (const auto& item : clients) {
                QWebSocket* client = item.first;
                QJsonObject wsJson = item.second;

                UserBiz bizUser;
                JsonObjectResult jResult = bizUser.deviceParamPush(wsJson);

                QJsonObject response;
                response["type"] = "deviceParam";
                response["data"] = jResult.data;
                if (jResult.isSuccess()) {
                    response["code"] = 200;
                    response["message"] = "成功";
                } else {
                    response["code"] = jResult.errorCode;
                    response["message"] = "失败";
                }

                wsJson["index"] = 1;
                ws->updateClientData(client, wsJson);
                ws->sendText(client, QJsonDocument(response).toJson(QJsonDocument::Compact));
            }

            // 不再每轮 cleanupThreadConnections：连接由本单线程池工作线程长期持有并复用，
            // 退出时随线程池/QThreadStorage 一并释放。
        });
    });
}
