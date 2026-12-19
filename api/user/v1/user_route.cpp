#include "user_route.h"
#include "../../../internal/service/user/user_service.h"

void RegisterUserServiceRoutes(QHttpServer& server, UserServiceImpl* impl)
{
    server.route("/api/v1/users", QHttpServerRequest::Method::Post,
                 [impl](const QHttpServerRequest& req) {
                     return impl->CreateUser(req);
                 });

    server.route("/api/v1/users", QHttpServerRequest::Method::Get,
                 [impl](const QHttpServerRequest& req) {
                     return impl->ListUsers(req);
                 });

    server.route("/api/v1/users/<arg>", QHttpServerRequest::Method::Get,
                 [&] (quint64 id, const QHttpServerRequest &request) {
        QByteArray systemId = request.headers().value("systemid").toByteArray();
        return impl->GetUserByIdDirect(systemId.toInt(), QString::number(id));
    });

    server.route("/api/v1/users/<arg>", QHttpServerRequest::Method::Put,
                 [&] (quint64 id, const QHttpServerRequest& request) {
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(request.body(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            return Status(InvalidParams);
        }
        QJsonObject obj = doc.object();
        obj["YHID"] = static_cast<qint64>(id);
        QByteArray systemId = request.headers().value("systemid").toByteArray();
        auto result = impl->UpdateUserById(systemId.toInt(), id, obj);
        return result;
    });

    server.route("/api/v1/user", QHttpServerRequest::Method::Get,
                  [impl](const QHttpServerRequest &request) {
        return impl->GetUserByIdDirect(request);
    });

    // 登录接口：POST /api/v1/login
    server.route("/api/v1/login", QHttpServerRequest::Method::Post,
                 [impl](const QHttpServerRequest& request) {
         QByteArray systemId = request.headers().value("systemId").toByteArray();
        return impl->Login(systemId.toInt(), request);
    });

    //获取用户列表接口：POST /api/v1/user/list
    server.route("/api/v1/user/list", QHttpServerRequest::Method::Post,
                 [impl](const QHttpServerRequest& request) {
         QByteArray systemId = request.headers().value("systemId").toByteArray();
        return impl->UserList(systemId.toInt(), request);
    });

    // ===== Protobuf 版接口（请求/响应均为 application/x-protobuf）=====
    // 查询用户（走鉴权链路）：请求 GetUserRequest -> 业务 FindById -> 响应 GetUserReply
    server.route("/api/v1/user/get.proto", QHttpServerRequest::Method::Post,
                 [impl](const QHttpServerRequest& request) {
        return impl->GetUserProto(request);
    });

    // 编解码自检（公开、无需鉴权、不依赖数据库）：回显 EchoRequest.text
    server.route("/api/v1/public/proto/echo", QHttpServerRequest::Method::Post,
                 [impl](const QHttpServerRequest& request) {
        return impl->EchoProto(request);
    });

    // 健康检查（公开、无需鉴权）：服务端跑一次 protobuf 编解码往返并返回 JSON 报告
    server.route("/api/v1/public/ping", QHttpServerRequest::Method::Get,
                 [impl](const QHttpServerRequest& request) {
        return impl->Ping(request);
    });
}
