#include "http_server.h"
#include "../pkg/middleware/auth.h"
#include "../conf/conf.h"
#include "../../cmd/server/appcontext.h"


using namespace qKratos::Middleware;

// 根据配置的 CORS 白名单解析应回显的 Access-Control-Allow-Origin。
// 含 "*" 或未配置 → 任意来源；否则仅当请求 Origin 命中白名单时回显该 Origin。
static QByteArray resolveCorsOrigin(const QHttpServerRequest& req)
{
    const QStringList allow = Config::instance()->server().allowOrigins;
    if (allow.isEmpty() || allow.contains(QStringLiteral("*")))
        return QByteArrayLiteral("*");

    const QString origin = QString::fromUtf8(req.value("Origin"));
    if (!origin.isEmpty() && allow.contains(origin, Qt::CaseInsensitive))
        return origin.toUtf8();
    return QByteArray();
}

HttpServer::HttpServer(const int &timeout, QObject *parent): QObject(parent)
{
    Q_UNUSED(timeout);
    m_server.afterRequest([](QHttpServerResponse&& resp, const QHttpServerRequest&req) {
        // CORS（来源按配置白名单解析，其余头/方法放开）
        const QByteArray origin = resolveCorsOrigin(req);
        if (!origin.isEmpty())
            resp.setHeader("Access-Control-Allow-Origin", origin);
        resp.setHeader("Access-Control-Allow-Headers", "*");
        resp.setHeader("Access-Control-Allow-Methods", "*");

        QHttpServerResponse r = std::move(resp);

        // 鉴权已下沉到各 route handler 入口（authenticate），此处只做日志 + 统一封装 + Recovery
        r = loggingMiddleware(std::move(r), req);   // Logging
        r = responseMiddleware(std::move(r), req);  // 统一格式 + Recovery
        return r;
    });
}

HttpServer::~HttpServer() = default;

bool HttpServer::listen(const QString &address, const quint16 &port)
{
    if (!m_server.listen(QHostAddress(address), port)) {
        return false;
    }
    qDebug() << QString(" Running on http://%1:%2").arg(address).arg(port);
    return true;
}

QHttpServerResponse HttpServer::responseMiddleware(QHttpServerResponse &&r, const QHttpServerRequest &req)
{
    try {
        // Protobuf 请求：响应为 application/x-protobuf 二进制，原样返回，
        // 跳过 JSON 统一封装（否则会把二进制当 JSON 解析导致损坏）。
        const QByteArray reqCt = req.headers().value("Content-Type").toByteArray().toLower();
        if (reqCt.startsWith("application/x-protobuf") || reqCt.startsWith("application/protobuf")) {
            return std::move(r);
        }

        int status = static_cast<int>(r.statusCode());
        bool isCustomErrorCode = status >= 1000;

        QJsonObject unified;

        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(r.data(), &err);
        QJsonObject body = (err.error == QJsonParseError::NoError && doc.isObject())
                               ? doc.object()
                               : QJsonObject{};

        if (body.value("__wrap").toBool()) {
            // 业务统一响应（Ok/Fail）：直接采用其中的 code / message / data
            unified["code"] = body.value("code").toInt(status);
            unified["message"] = body.value("message").toString(getMessage(status));
            if (body.contains("data"))
                unified["data"] = body.value("data");
            else
                unified["data"] = QJsonObject{};
        } else {
            // 默认封装：code=HTTP 状态码，message=getMessage(status)，data=业务裸数据
            unified["code"] = status;
            unified["message"] = getMessage(status);
            unified["data"] = body;
        }

        // 自定义错误码始终返回 HTTP 200，错误信息在 JSON body 中
        return JsonResponse(unified, isCustomErrorCode ? QHttpServerResponse::StatusCode::Ok : r.statusCode());

    } catch (...) {
        return QHttpServerResponse(QHttpServerResponse::StatusCode::InternalServerError);
    }
}

QHttpServerResponse HttpServer::loggingMiddleware(QHttpServerResponse &&r, const QHttpServerRequest &req)
{
    // 日志请求/响应
    qInfo() << QString("Request: %1 %2").arg(methodToString(req.method()), req.url().path());
    qInfo() << QString("Response: %1").arg(static_cast<int>(r.statusCode()));
    return std::move(r);  // 不修改响应
}

QString HttpServer::getMessage(int status)
{
    // 消息统一来自集中定义 errorMessage（internal/pkg/error/error_code.h）
    return qKratos::Error::errorMessage(status);
}
