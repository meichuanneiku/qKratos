#include "user_route.h"
#include "../../../internal/service/user/user_service.h"
#include "../../../internal/pkg/http/request_data.h"
#include "../../../internal/pkg/response/response.h"
#include "../../../internal/pkg/middleware/auth.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <optional>

using namespace qKratos::Middleware;

// 说明：本机 Qt 5.12 的 QHttpServerFutureResponse(QtConcurrent) 异步回填路径运行时会抛
// std::out_of_range(map::at) 崩溃，故此处采用同步处理（在 HTTP 线程内执行）。HTTP 服务本身
// 已运行在独立线程，不阻塞主线程。RequestData 仍用于统一提取 headers/body/query/claims。
//
// 鉴权：每个 handler 入口先调用 authenticate(req)（在业务执行之前完成 JWT + Casbin 校验），
// 避免"业务先执行、afterRequest 才鉴权"导致未授权请求也真实落库的问题。
void RegisterUserServiceRoutes(QHttpServer& server, UserServiceImpl* impl)
{
    server.route("/api/v1/users", QHttpServerRequest::Method::Post,
                 [impl](const QHttpServerRequest& req) {
        if (auto fail = authenticate(req)) return std::move(*fail);
        return impl->CreateUser(RequestData::from(req));
    });

    server.route("/api/v1/users", QHttpServerRequest::Method::Get,
                 [impl](const QHttpServerRequest& req) {
        if (auto fail = authenticate(req)) return std::move(*fail);
        return impl->ListUsers(RequestData::from(req));
    });

    server.route("/api/v1/users/<arg>", QHttpServerRequest::Method::Get,
                 [impl](quint64 id, const QHttpServerRequest &req) {
        if (auto fail = authenticate(req)) return std::move(*fail);
        RequestData rd = RequestData::from(req);
        int systemId = rd.headers.value("systemid").toInt();
        return impl->GetUserByIdDirect(systemId, QString::number(id));
    });

    server.route("/api/v1/users/<arg>", QHttpServerRequest::Method::Put,
                 [impl](quint64 id, const QHttpServerRequest& req) {
        if (auto fail = authenticate(req)) return std::move(*fail);
        RequestData rd = RequestData::from(req);
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(rd.body, &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject())
            return Status(InvalidParams);
        QJsonObject obj = doc.object();
        obj["YHID"] = static_cast<qint64>(id);
        int systemId = rd.headers.value("systemid").toInt();
        return impl->UpdateUserById(systemId, id, obj);
    });

    server.route("/api/v1/user", QHttpServerRequest::Method::Get,
                 [impl](const QHttpServerRequest &req) {
        if (auto fail = authenticate(req)) return std::move(*fail);
        return impl->GetUserByIdDirect(RequestData::from(req));
    });

    // 登录接口：POST /api/v1/login（白名单，authenticate 内部放行并清空上下文）
    server.route("/api/v1/login", QHttpServerRequest::Method::Post,
                 [impl](const QHttpServerRequest& req) {
        if (auto fail = authenticate(req)) return std::move(*fail);
        RequestData rd = RequestData::from(req);
        return impl->Login(rd.headers.value("systemId").toInt(), rd);
    });

    // 获取用户列表接口：POST /api/v1/user/list
    server.route("/api/v1/user/list", QHttpServerRequest::Method::Post,
                 [impl](const QHttpServerRequest& req) {
        if (auto fail = authenticate(req)) return std::move(*fail);
        RequestData rd = RequestData::from(req);
        return impl->UserList(rd.headers.value("systemId").toInt(), rd);
    });

    // ===== Protobuf 版接口 =====
    server.route("/api/v1/user/get.proto", QHttpServerRequest::Method::Post,
                 [impl](const QHttpServerRequest& req) {
        if (auto fail = authenticate(req)) return std::move(*fail);
        return impl->GetUserProto(RequestData::from(req));
    });

    server.route("/api/v1/public/proto/echo", QHttpServerRequest::Method::Post,
                 [impl](const QHttpServerRequest& req) {
        if (auto fail = authenticate(req)) return std::move(*fail);
        return impl->EchoProto(RequestData::from(req));
    });

    server.route("/api/v1/public/ping", QHttpServerRequest::Method::Get,
                 [impl](const QHttpServerRequest& req) {
        if (auto fail = authenticate(req)) return std::move(*fail);
        return impl->Ping(RequestData::from(req));
    });
}
