#include "request_data.h"

#include <QHttpServerRequest>
#include "../middleware/auth.h"

RequestData RequestData::from(const QHttpServerRequest &req)
{
    RequestData d;

    // HTTP 头名大小写不敏感：统一转小写 key，业务层统一用 "systemid" 等小写名访问，
    // 避免 "systemId" / "systemid" 混用导致取不到值。
    const QVariantMap rawHeaders = req.headers();
    for (auto it = rawHeaders.constBegin(); it != rawHeaders.constEnd(); ++it)
        d.headers.insert(it.key().toLower(), it.value());

    d.body = req.body();
    d.query = req.query();
    d.url = req.url();
    d.method = qKratos::Middleware::methodToString(req.method());
    d.user = qKratos::Middleware::currentUser();   // 必须在 HTTP 线程内提取（线程本地存储）
    return d;
}