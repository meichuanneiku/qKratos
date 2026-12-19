#include "request_data.h"

#include <QHttpServerRequest>
#include "../middleware/auth.h"

RequestData RequestData::from(const QHttpServerRequest &req)
{
    RequestData d;
    d.headers = req.headers();
    d.body = req.body();
    d.query = req.query();
    d.url = req.url();
    d.method = qKratos::Middleware::methodToString(req.method());
    d.user = qKratos::Middleware::currentUser();   // 必须在 HTTP 线程内提取（线程本地存储）
    return d;
}