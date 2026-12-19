#include "jobpanel.h"

#include <QJsonDocument>
#include <QDebug>
#include <QtConcurrent>
#include <QMetaObject>

#include "../../../internal/server/websocket_server.h"
#include "../../../internal/biz/user/user_biz.h"
#include "../../../internal/data/data.h"

void JobPanel::deviceParam(QString cronExpr)
{
    auto* scheduler = AppContext::instance().scheduler();

    if (!scheduler) return;

    if (!m_sDeviceParamId.isEmpty()) {
        return;
    }

    m_sDeviceParamId = scheduler->addJob(cronExpr.toStdString(), [=]() {
        // 线程池异步执行 DB 查询；WebSocket 发送经 WebSocketServer 切回其所属线程，线程安全
        QtConcurrent::run([=]() {
            WebSocketServer* ws = WebSocketServer::instance();
            if (!ws) return;

            const auto clients = ws->snapshot();
            qDebug() << "ws client count =" << clients.size();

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

            // 清理本(池)线程创建的线程本地 DB 连接，避免退出时被主线程跨线程销毁 socket
            DataBaseManager::instance()->cleanupThreadConnections();
        });
    });
}
