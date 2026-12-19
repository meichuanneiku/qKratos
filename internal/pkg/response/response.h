#pragma once

#include <QHttpServerResponse>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include "../error/error_code.h"
using namespace  qKratos::Error;

namespace qKratos::Response {


inline QHttpServerResponse JsonResponse(const QJsonDocument &doc,
                                QHttpServerResponse::StatusCode status = QHttpServerResponse::StatusCode::Ok)
{
    return QHttpServerResponse("application/json; charset=utf-8",  doc.toJson(QJsonDocument::Compact), status);
}

inline QHttpServerResponse JsonResponse(const QJsonObject &obj,
                                QHttpServerResponse::StatusCode status = QHttpServerResponse::StatusCode::Ok)
{
    return JsonResponse(QJsonDocument(obj), status);
}

inline QHttpServerResponse JsonResponse(const QJsonArray &arr,
                                QHttpServerResponse::StatusCode status = QHttpServerResponse::StatusCode::Ok)
{
    return JsonResponse(QJsonDocument(arr), status);
}

// 统一成功响应：code=Success(200)，message 取自集中定义，data 为业务数据
inline QHttpServerResponse Ok(const QJsonObject &data = QJsonObject())
{
    QJsonObject obj;
    obj["__wrap"] = true;
    obj["code"] = static_cast<int>(Success);
    obj["message"] = errorMessage(Success);
    obj["data"] = data;
    return JsonResponse(obj);
}

// 统一失败响应：code/message 均取自集中定义（ErrorCode + errorMessage），data 可选
inline QHttpServerResponse Fail(ErrorCode code, const QJsonObject &data = QJsonObject())
{
    QJsonObject obj;
    obj["__wrap"] = true;
    obj["code"] = static_cast<int>(code);
    obj["message"] = errorMessage(code);
    obj["data"] = data;
    return JsonResponse(obj);
}

inline QHttpServerResponse TextResponse(const QString &text,
                                QHttpServerResponse::StatusCode status = QHttpServerResponse::StatusCode::Ok)
{
    return QHttpServerResponse("text/plain; charset=utf-8",  text.toUtf8(), status);
}

/*inline QHttpServerResponse ErrorResponse(const QString &text,
                                QHttpServerResponse::StatusCode status = QHttpServerResponse::StatusCode::NoContent)
{
    return TextResponse(text, status);
}

inline QHttpServerResponse DeleteResponse(
                                QHttpServerResponse::StatusCode status = QHttpServerResponse::StatusCode::NoContent)
{
    return JsonResponse(SuccessBody(), status);
}*/

inline QHttpServerResponse Status(ErrorCode code)
{
    return QHttpServerResponse(static_cast<QHttpServerResponse::StatusCode>(code));
}

inline QHttpServerResponse Status(QHttpServerResponse::StatusCode code = QHttpServerResponse::StatusCode::Ok)
{
    return QHttpServerResponse(code);
}

} // namespace qratos::response
