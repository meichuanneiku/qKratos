#ifndef REQUESTDATA_H
#define REQUESTDATA_H

#include <QByteArray>
#include <QVariantMap>
#include <QVariant>
#include <QUrl>
#include <QUrlQuery>
#include <QString>

class QHttpServerRequest;

// 可拷贝的请求快照：在 HTTP 线程从 QHttpServerRequest 提取（含当前登录用户 claims），
// 之后可安全地传入线程池执行，避免跨线程使用不可拷贝/线程本地的请求上下文。
struct RequestData {
    QVariantMap headers;
    QByteArray  body;
    QUrlQuery   query;
    QUrl        url;
    QString     method;
    QVariant    user;   // 当前用户（Claims），来自 auth 中间件

    static RequestData from(const QHttpServerRequest &req);
};

#endif // REQUESTDATA_H