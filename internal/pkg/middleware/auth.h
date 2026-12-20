#pragma once

#include <QtHttpServer/qhttpserverresponse.h>
#include <QtHttpServer/qhttpserverrequest.h>
#include <QVariant>
#include <QThreadStorage>
#include <optional>

#include "../jwt/jwt.h"
#include "../casbin/casbin_dm_adapter.h"
#include "../response/response.h"

using namespace qKratos::Response;
using namespace qKratos::JWT;
using namespace qKratos::Casbin;

namespace qKratos::Middleware {

inline QThreadStorage<QVariant>& currentUserStorage()
{
    static QThreadStorage<QVariant> storage;
    return storage;
}

// 业务层直接调用
inline QVariant currentUser()
{
    return currentUserStorage().localData();   // 自动返回 QVariant()
}

// 设置当前用户
inline void setCurrentUser(const QVariant& user)
{
    currentUserStorage().setLocalData(user);
}

// 工具函数：Method → QString
inline QString methodToString(QHttpServerRequest::Method m) {
    switch (m) {
    case QHttpServerRequest::Method::Get:     return "GET";
    case QHttpServerRequest::Method::Post:    return "POST";
    case QHttpServerRequest::Method::Put:     return "PUT";
    case QHttpServerRequest::Method::Delete:  return "DELETE";
    case QHttpServerRequest::Method::Head:    return "HEAD";
    case QHttpServerRequest::Method::Options: return "OPTIONS";
    case QHttpServerRequest::Method::Patch:   return "PATCH";
    case QHttpServerRequest::Method::Connect: return "CONNECT";
    default:                                  return "UNKNOWN";
    }
}

//白名单
inline bool authWhitelist(QString path){
    if( path == "/api/v1/login"
        || path.startsWith("/api/v1/public/")
        || path.startsWith("/api/v1/timeout")
        || path.startsWith("/api/v1/docs") ) {   // 在线 API 文档（Swagger）：/api/v1/docs 与 /api/v1/docs.json
        return true;
    }
    return false;
}

// 鉴权：必须在业务 handler **之前** 调用（避免未授权请求先执行业务造成写库等副作用）。
// 通过返回 std::nullopt；失败返回应直接回给客户端的响应（401/403）。
// 通过时会在本线程设置 currentUser，供后续 RequestData::from 提取 claims。
inline std::optional<QHttpServerResponse> authenticate(const QHttpServerRequest& req)
{
    const QString path = req.url().path();

    // 公开接口：清空当前用户上下文后放行
    if (authWhitelist(path)) {
        setCurrentUser(QVariant());
        return std::nullopt;
    }

    const QString auth = req.value("Authorization");
    if (!auth.startsWith("Bearer ", Qt::CaseInsensitive)) {
        return Status(QHttpServerResponder::StatusCode::Unauthorized);
    }

    const QString token = auth.mid(7);
    QVariant result = JwtHelper::verify(token);
    if (!result.isValid()) {
        return Status(Unauthorized);
    }

    setCurrentUser(result);

    // Casbin 权限判断
    const Claims claims = result.value<Claims>();
    const QString method = methodToString(req.method());
    if (!enforce(claims.name, path, method)) {
        return Status(Forbidden);
    }

    return std::nullopt;
}

} // namespace
